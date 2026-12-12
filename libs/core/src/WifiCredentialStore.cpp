#include "brick/core/network/WifiCredentialStore.h"

#include <cstddef>
#include <cstring>

#include "brick/core/network/WifiConfigCheck.h"

namespace brick::core::network
{

namespace
{
    constexpr std::uint32_t kMagic = 0x31465742U;  // "BWF1"

    /// FNV-1a over the record up to its check field.
    std::uint32_t check_of(const WifiCredentialStore::Record& record)
    {
        const auto*   bytes = reinterpret_cast<const std::uint8_t*>(&record);
        std::uint32_t hash  = 2166136261U;
        for (std::size_t index = 0; index < offsetof(WifiCredentialStore::Record, check); ++index)
            hash = (hash ^ bytes[index]) * 16777619U;
        return hash;
    }

    void seal(WifiCredentialStore::Record& record)
    {
        record.magic = kMagic;
        record.check = check_of(record);
    }
}  // namespace

WifiCredentialStore::WifiCredentialStore(interfaces::storage::IByteStorage& storage, std::uint32_t address,
                                         std::size_t capacity)
    : storage_(storage), address_(address),
      capacity_(capacity == 0 ? 1 : (capacity < kMaxNetworks ? capacity : kMaxNetworks))
{
    refresh_();
}

Status WifiCredentialStore::load()
{
    stored_ = false;
    count_  = 0;
    for (std::size_t slot = 0; slot < capacity_; ++slot)
    {
        // Read straight into the next place; it counts once it is checked.
        Record&      record  = records_[count_];
        const auto   address = static_cast<std::uint32_t>(address_ + slot * kRecordBytes);
        const Status status  = storage_.read(address, &record, kRecordBytes);
        if (!is_ok(status) && slot == 0)
        {
            record = Record{};
            return status;
        }
        if (!is_ok(status))
            break;
        record.ssid[sizeof(record.ssid) - 1]         = '\0';
        record.password[sizeof(record.password) - 1] = '\0';
        if (record.magic != kMagic || record.check != check_of(record))
        {
            record = Record{};
            if (slot == 0)
                return Status::not_found;
            break;
        }
        stored_ = true;
        if (record.ssid[0] == '\0')
            break;  // the end of the list, or "no network"
        bool seen = false;
        for (std::size_t index = 0; index < count_ && !seen; ++index)
            seen = same_ssid(records_[index].ssid, record.ssid);
        if (!seen)
            ++count_;
    }
    if (count_ < kMaxNetworks)
        records_[count_] = Record{};
    refresh_();
    return Status::ok;
}

Status WifiCredentialStore::save(const interfaces::network::WifiCredentials& credentials)
{
    if (const Status status = check_credentials(credentials); !is_ok(status))
        return status;
    Record record;
    if (const Status status = copy_text(record.ssid, sizeof(record.ssid), credentials.ssid); !is_ok(status))
        return status;
    const char* password = credentials.password == nullptr ? "" : credentials.password;
    if (const Status status = copy_text(record.password, sizeof(record.password), password); !is_ok(status))
        return status;
    record.hidden = credentials.hidden ? 1 : 0;

    // The place the others move up into: the same network's, a free one, or
    // the last (the network chosen longest ago goes).
    std::size_t end = count_;
    for (std::size_t index = 0; index < count_; ++index)
        if (same_ssid(records_[index].ssid, record.ssid))
        {
            end = index;
            break;
        }
    if (end == count_)
    {
        if (count_ < capacity_)
            ++count_;
        else
            end = capacity_ - 1;
    }
    for (std::size_t index = end; index > 0; --index)
        records_[index] = records_[index - 1];
    records_[0] = record;
    return write_();
}

Status WifiCredentialStore::forget()
{
    count_ = 0;
    return write_();
}

Status WifiCredentialStore::forget(const char* ssid)
{
    if (ssid == nullptr)
        return Status::invalid_argument;
    for (std::size_t index = 0; index < count_; ++index)
    {
        if (!same_ssid(records_[index].ssid, ssid))
            continue;
        for (std::size_t next = index + 1; next < count_; ++next)
            records_[next - 1] = records_[next];
        --count_;
        return write_();
    }
    return Status::not_found;
}

const interfaces::network::WifiCredentials* WifiCredentialStore::network() const
{
    return count() > 0 ? &credentials_[0] : nullptr;
}

Status WifiCredentialStore::write_()
{
    for (std::size_t index = 0; index < count_; ++index)
        seal(records_[index]);
    std::size_t records = count_;
    if (count_ < capacity_)
    {
        records_[count_] = Record{};
        seal(records_[count_]);
        ++records;
    }
    refresh_();
    stored_ = false;
    if (const Status status = storage_.write(address_, records_.data(), records * kRecordBytes); !is_ok(status))
        return status;
    stored_ = true;
    return Status::ok;
}

void WifiCredentialStore::refresh_()
{
    for (std::size_t index = 0; index < kMaxNetworks; ++index)
    {
        credentials_[index].ssid     = records_[index].ssid;
        credentials_[index].password = records_[index].password;
        credentials_[index].hidden   = records_[index].hidden != 0;
    }
}

}  // namespace brick::core::network
