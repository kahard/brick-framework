#include "brick/platform/stm32/h7/Stm32UsbHost.h"

#include "usbh_msc.h"

namespace brick::platform::stm32::h7
{

namespace
{

    // HPRT, the host port control and status register of the OTG core.
    constexpr std::uintptr_t kHostPortRegisterOffset = 0x440U;
    constexpr std::uint32_t  kHostChannels           = 16;
    constexpr std::uint32_t  kUsbIrqPriority         = 5;
    constexpr std::uint32_t  kVbusOffMs              = 100;
    constexpr std::uint32_t  kVbusSettleMs           = 250;
    constexpr std::uint32_t  kEnumerationRetryMs     = 3000;

    USBH_HandleTypeDef* host_of(HCD_HandleTypeDef* hcd)
    {
        return hcd == nullptr ? nullptr : static_cast<USBH_HandleTypeDef*>(hcd->pData);
    }

    HCD_HandleTypeDef* hcd_of(USBH_HandleTypeDef* host)
    {
        return host == nullptr ? nullptr : static_cast<HCD_HandleTypeDef*>(host->pData);
    }

}  // namespace

Stm32UsbHost* Stm32UsbHost::active_ = nullptr;

void Stm32UsbHost::user_callback_(USBH_HandleTypeDef*, uint8_t event)
{
    if (active_ == nullptr)
        return;
    active_->connected_    = event != HOST_USER_DISCONNECTION;
    active_->class_active_ = event == HOST_USER_CLASS_ACTIVE;
}

Status Stm32UsbHost::begin()
{
    // 48 MHz from PLL3 Q; its output can only be switched on while PLL3 is
    // off, so it is LtdcDisplay's to start.
    if (__HAL_RCC_GET_FLAG(RCC_FLAG_PLL3RDY) == 0U || (RCC->PLLCFGR & RCC_PLLCFGR_DIVQ3EN) == 0U)
        return Status::not_ready;
    __HAL_RCC_USB_CONFIG(RCC_USBCLKSOURCE_PLL3);
    HAL_PWREx_EnableUSBVoltageDetector();

    configure(config_.power, GPIO_MODE_OUTPUT_PP);
    // Some pendrives keep their controller in reset unless VBUS was off for a
    // while before the host core starts probing the port.
    set_power(false);
    HAL_Delay(kVbusOffMs);
    set_power(true);
    HAL_Delay(kVbusSettleMs);

    active_                       = this;
    hcd_.Instance                 = USB_OTG_HS;
    hcd_.Init.Host_channels       = kHostChannels;
    hcd_.Init.speed               = HCD_SPEED_FULL;
    hcd_.Init.dma_enable          = DISABLE;
    hcd_.Init.phy_itface          = HCD_PHY_EMBEDDED;
    hcd_.Init.Sof_enable          = ENABLE;
    hcd_.Init.low_power_enable    = DISABLE;
    hcd_.Init.vbus_sensing_enable = DISABLE;
    hcd_.Init.use_dedicated_ep1   = DISABLE;
    hcd_.Init.use_external_vbus   = DISABLE;
    // USBH_Init() calls USBH_LL_Init(), which links the two handles and
    // starts the HCD.
    if (USBH_Init(&host_, user_callback_, config_.host_id) != USBH_OK || hcd_of(&host_) != &hcd_)
        return Status::error;
    if (USBH_RegisterClass(&host_, USBH_MSC_CLASS) != USBH_OK)
        return Status::error;
    return USBH_Start(&host_) == USBH_OK ? Status::ok : Status::error;
}

void Stm32UsbHost::process()
{
    if (active_ != this)
        return;
    const bool present = port_connected();
    if (present && !port_present_)
        attach_tick_ = HAL_GetTick();
    port_present_ = present;
    USBH_Process(&host_);

    // A device that stays attached without its class starting (a lost first
    // descriptor exchange) is enumerated again.
    if (present && !class_active_ && HAL_GetTick() - attach_tick_ > kEnumerationRetryMs)
    {
        (void)USBH_ReEnumerate(&host_);
        attach_tick_ = HAL_GetTick();
    }
}

bool Stm32UsbHost::port_connected() const
{
    const auto* host_port = reinterpret_cast<volatile const std::uint32_t*>(reinterpret_cast<std::uintptr_t>(USB_OTG_HS)
                                                                            + kHostPortRegisterOffset);
    return (*host_port & USB_OTG_HPRT_PCSTS) != 0U;
}

bool Stm32UsbHost::storage_ready() const
{
    return class_active_ && USBH_MSC_IsReady(const_cast<USBH_HandleTypeDef*>(&host_)) != 0;
}

Status Stm32UsbHost::read_blocks(std::uint32_t block, std::uint8_t* data, std::uint32_t count)
{
    if (!storage_ready())
        return Status::not_ready;
    return USBH_MSC_Read(&host_, 0, block, data, count) == USBH_OK ? Status::ok : Status::error;
}

Status Stm32UsbHost::write_blocks(std::uint32_t block, std::uint8_t* data, std::uint32_t count)
{
    if (!storage_ready())
        return Status::not_ready;
    return USBH_MSC_Write(&host_, 0, block, data, count) == USBH_OK ? Status::ok : Status::error;
}

void Stm32UsbHost::set_power(bool on)
{
    write(config_.power, on);
}

void Stm32UsbHost::configure_pins()
{
    configure(config_.minus);
    configure(config_.plus);
}

}  // namespace brick::platform::stm32::h7

using brick::platform::stm32::h7::hcd_of;
using brick::platform::stm32::h7::host_of;
using brick::platform::stm32::h7::Stm32UsbHost;

extern "C" void OTG_HS_IRQHandler()
{
    if (Stm32UsbHost::active_ != nullptr)
        HAL_HCD_IRQHandler(&Stm32UsbHost::active_->hcd());
}

extern "C" void HAL_HCD_MspInit(HCD_HandleTypeDef* hhcd)
{
    if (hhcd == nullptr || hhcd->Instance != USB_OTG_HS || Stm32UsbHost::active_ == nullptr)
        return;
    Stm32UsbHost::active_->configure_pins();
    __HAL_RCC_USB1_OTG_HS_CLK_ENABLE();
    // Without an external ULPI PHY its clock must stay off in sleep mode.
    __HAL_RCC_USB1_OTG_HS_ULPI_CLK_SLEEP_DISABLE();
    HAL_NVIC_SetPriority(OTG_HS_IRQn, brick::platform::stm32::h7::kUsbIrqPriority, 0);
    HAL_NVIC_EnableIRQ(OTG_HS_IRQn);
}

extern "C" void HAL_HCD_MspDeInit(HCD_HandleTypeDef* hhcd)
{
    if (hhcd == nullptr || hhcd->Instance != USB_OTG_HS)
        return;
    HAL_NVIC_DisableIRQ(OTG_HS_IRQn);
    __HAL_RCC_USB1_OTG_HS_CLK_DISABLE();
}

extern "C" void HAL_HCD_SOF_Callback(HCD_HandleTypeDef* hhcd)
{
    if (USBH_HandleTypeDef* host = host_of(hhcd); host != nullptr)
        USBH_LL_IncTimer(host);
}

extern "C" void HAL_HCD_Connect_Callback(HCD_HandleTypeDef* hhcd)
{
    if (USBH_HandleTypeDef* host = host_of(hhcd); host != nullptr)
        (void)USBH_LL_Connect(host);
}

extern "C" void HAL_HCD_Disconnect_Callback(HCD_HandleTypeDef* hhcd)
{
    if (USBH_HandleTypeDef* host = host_of(hhcd); host != nullptr)
        (void)USBH_LL_Disconnect(host);
}

extern "C" void HAL_HCD_PortEnabled_Callback(HCD_HandleTypeDef* hhcd)
{
    if (USBH_HandleTypeDef* host = host_of(hhcd); host != nullptr)
        USBH_LL_PortEnabled(host);
}

extern "C" void HAL_HCD_PortDisabled_Callback(HCD_HandleTypeDef* hhcd)
{
    if (USBH_HandleTypeDef* host = host_of(hhcd); host != nullptr)
        USBH_LL_PortDisabled(host);
}

extern "C" void HAL_HCD_HC_NotifyURBChange_Callback(HCD_HandleTypeDef*, uint8_t, HCD_URBStateTypeDef)
{
}

extern "C" USBH_StatusTypeDef USBH_LL_Init(USBH_HandleTypeDef* phost)
{
    if (Stm32UsbHost::active_ == nullptr)
        return USBH_FAIL;
    HCD_HandleTypeDef& hcd = Stm32UsbHost::active_->hcd();
    hcd.pData              = phost;
    phost->pData           = &hcd;
    if (hcd.State != HAL_HCD_STATE_RESET)
        return USBH_OK;
    if (HAL_HCD_Init(&hcd) != HAL_OK)
        return USBH_FAIL;
    USBH_LL_SetTimer(phost, HAL_HCD_GetCurrentFrame(&hcd));
    return USBH_OK;
}

extern "C" USBH_StatusTypeDef USBH_LL_DeInit(USBH_HandleTypeDef* phost)
{
    HCD_HandleTypeDef* hcd = hcd_of(phost);
    return hcd != nullptr && HAL_HCD_DeInit(hcd) == HAL_OK ? USBH_OK : USBH_FAIL;
}

extern "C" USBH_StatusTypeDef USBH_LL_Start(USBH_HandleTypeDef* phost)
{
    HCD_HandleTypeDef* hcd = hcd_of(phost);
    return hcd != nullptr && HAL_HCD_Start(hcd) == HAL_OK ? USBH_OK : USBH_FAIL;
}

extern "C" USBH_StatusTypeDef USBH_LL_Stop(USBH_HandleTypeDef* phost)
{
    HCD_HandleTypeDef* hcd = hcd_of(phost);
    return hcd != nullptr && HAL_HCD_Stop(hcd) == HAL_OK ? USBH_OK : USBH_FAIL;
}

extern "C" USBH_SpeedTypeDef USBH_LL_GetSpeed(USBH_HandleTypeDef* phost)
{
    HCD_HandleTypeDef* hcd = hcd_of(phost);
    if (hcd != nullptr && HAL_HCD_GetCurrentSpeed(hcd) == HCD_DEVICE_SPEED_LOW)
        return USBH_SPEED_LOW;
    return USBH_SPEED_FULL;
}

extern "C" USBH_StatusTypeDef USBH_LL_ResetPort(USBH_HandleTypeDef* phost)
{
    HCD_HandleTypeDef* hcd = hcd_of(phost);
    return hcd != nullptr && HAL_HCD_ResetPort(hcd) == HAL_OK ? USBH_OK : USBH_FAIL;
}

extern "C" uint32_t USBH_LL_GetLastXferSize(USBH_HandleTypeDef* phost, uint8_t pipe)
{
    HCD_HandleTypeDef* hcd = hcd_of(phost);
    return hcd == nullptr ? 0U : HAL_HCD_HC_GetXferCount(hcd, pipe);
}

extern "C" USBH_StatusTypeDef USBH_LL_OpenPipe(USBH_HandleTypeDef* phost, uint8_t pipe, uint8_t epnum, uint8_t dev,
                                               uint8_t speed, uint8_t type, uint16_t mps)
{
    HCD_HandleTypeDef* hcd = hcd_of(phost);
    return hcd != nullptr && HAL_HCD_HC_Init(hcd, pipe, epnum, dev, speed, type, mps) == HAL_OK ? USBH_OK : USBH_FAIL;
}

extern "C" USBH_StatusTypeDef USBH_LL_ActivatePipe(USBH_HandleTypeDef*, uint8_t)
{
    return USBH_OK;
}

extern "C" USBH_StatusTypeDef USBH_LL_ClosePipe(USBH_HandleTypeDef* phost, uint8_t pipe)
{
    HCD_HandleTypeDef* hcd = hcd_of(phost);
    return hcd != nullptr && HAL_HCD_HC_Halt(hcd, pipe) == HAL_OK ? USBH_OK : USBH_FAIL;
}

extern "C" USBH_StatusTypeDef USBH_LL_SubmitURB(USBH_HandleTypeDef* phost, uint8_t pipe, uint8_t direction,
                                                uint8_t type, uint8_t token, uint8_t* buf, uint16_t len, uint8_t ping)
{
    HCD_HandleTypeDef* hcd = hcd_of(phost);
    return hcd != nullptr && HAL_HCD_HC_SubmitRequest(hcd, pipe, direction, type, token, buf, len, ping) == HAL_OK ?
               USBH_OK :
               USBH_FAIL;
}

extern "C" USBH_URBStateTypeDef USBH_LL_GetURBState(USBH_HandleTypeDef* phost, uint8_t pipe)
{
    HCD_HandleTypeDef* hcd = hcd_of(phost);
    return hcd == nullptr ? USBH_URB_ERROR : static_cast<USBH_URBStateTypeDef>(HAL_HCD_HC_GetURBState(hcd, pipe));
}

extern "C" USBH_StatusTypeDef USBH_LL_DriverVBUS(USBH_HandleTypeDef*, uint8_t state)
{
    if (Stm32UsbHost::active_ != nullptr)
        Stm32UsbHost::active_->set_power(state != 0U);
    return USBH_OK;
}

extern "C" USBH_StatusTypeDef USBH_LL_SetToggle(USBH_HandleTypeDef* phost, uint8_t pipe, uint8_t toggle)
{
    HCD_HandleTypeDef* hcd = hcd_of(phost);
    if (hcd == nullptr)
        return USBH_FAIL;
    if (hcd->hc[pipe].ep_is_in != 0U)
        hcd->hc[pipe].toggle_in = toggle;
    else
        hcd->hc[pipe].toggle_out = toggle;
    return USBH_OK;
}

extern "C" uint8_t USBH_LL_GetToggle(USBH_HandleTypeDef* phost, uint8_t pipe)
{
    HCD_HandleTypeDef* hcd = hcd_of(phost);
    if (hcd == nullptr)
        return 0U;
    return hcd->hc[pipe].ep_is_in != 0U ? hcd->hc[pipe].toggle_in : hcd->hc[pipe].toggle_out;
}

extern "C" void USBH_Delay(uint32_t delay)
{
    HAL_Delay(delay);
}
