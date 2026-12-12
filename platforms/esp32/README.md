# BRICK ESP32 Platform

ESP32 adapters for BRICK interfaces. These headers intentionally depend on
ESP-IDF and are kept outside `brick-core` and `brick-interfaces`.

The P4 adapters include standalone MIPI-DSI and GT911 drivers plus JC1060
1024x600 hardware profiles. They are independent of ESPHome components.

`network/` holds Wi-Fi (`EspWifi`: station and hotspot; on the ESP32-P4
through the ESP32-C6 co-processor with `esp_wifi_remote` + `esp_hosted`),
Ethernet on the internal EMAC (`EspEthernet`), a non-blocking DNS resolver and
TCP socket. See [docs/network.md](../../docs/network.md).

Settings and documents kept without a card: `EspNvsStorage` (a small NVS
blob, e.g. the Wi-Fi network) and `EspPartitionStorage`, an `IByteStorage`
over a data partition of the flash named in `partitions.csv`. It rewrites
each 4 KB sector a write touches, so it behaves like an EEPROM; with
`DocumentStore` (copies aligned to `kSectorBytes`) a document survives a
power cut during a write.

The ESP32-S3 RGB display (`St7701sRgbDisplay`) with two or three frame
buffers and bounce buffers copies into them with a GDMA memory-to-memory
channel:
`copy_to_frame_buffer()` returns while the copy runs and
`wait_for_transfer_complete()` waits for it. The pixels must lie in internal
DMA RAM and each row of the area must start and end on a cache line
(`dma_alignment_bytes`, 64 B); other copies are made by the CPU. The copies
load the PSRAM at full speed: a panel DMA that reads the frame buffer
directly is left short of data and the picture shifts sideways (seen on the
S3 480x480 panel; a restart of the panel DMA at each VSYNC disturbs the page
flips). Without bounce buffers the driver therefore copies by the CPU. The
channel and its link lists use ESP-IDF's private GDMA API (`esp_private/gdma.h`,
`gdma_link.h`, as esp_lcd does), so a newer ESP-IDF may need changes there;
`esp_async_memcpy` is not used because it allocates memory for every copy.
