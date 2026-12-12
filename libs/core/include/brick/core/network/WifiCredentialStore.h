#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "brick/Status.h"
#include "brick/interfaces/network/WifiTypes.h"
#include "brick/interfaces/storage/IByteStorage.h"

namespace brick::core::network
{

/// The Wi-Fi networks chosen on the device (e.g. on its setup page), kept in
/// byte storage (EEPROM, NVS, a file) across restarts: up to capacity checked
/// records of kRecordBytes from address (footprint(capacity) bytes), the one
/// chosen last first. With one place (the default) it is the single record
/// of earlier versions, so a network saved by them is read. The first record
/// can also say "no network": the user forgot them all and wants the hotspot.
///
/// Each record is checked on its own: if the power goes while several are
/// written, a network may be kept twice (read once) or lost, never garbled.
class WifiCredentialStore final
{
public:
    struct Record
    {
        std::uint32_t magic                                                     = 0;
        char          ssid[interfaces::network::kWifiSsidMaxLength + 1]         = {};
        char          password[interfaces::network::kWifiPasswordMaxLength + 1] = {};
        std::uint8_t  hidden                                                    = 0;
        std::uint8_t  reserved[2]                                               = {};
        std::uint32_t check                                                     = 0;
    };
    static constexpr std::size_t kRecordBytes = sizeof(Record);
    /// The most networks one store keeps.
    static constexpr std::size_t kMaxNetworks = 5;

    /// The bytes capacity networks take in the storage.
    static constexpr std::size_t footprint(std::size_t capacity) { return capacity * kRecordBytes; }

    /// capacity: networks kept, 1 to kMaxNetworks (more are cut to it).
    explicit WifiCredentialStore(interfaces::storage::IByteStorage& storage, std::uint32_t address = 0,
                                 std::size_t capacity = 1);

    /// Reads the records. Status::not_found when the first one was never
    /// written or is damaged; then stored() is false. A damaged later one
    /// ends the list.
    Status load();
    /// Keeps the network first (in place of one with the same SSID); with
    /// every place taken, the one chosen longest ago goes. Checked like
    /// WifiManager does: SSID 1..32, password empty or 8..63 characters.
    Status save(const interfaces::network::WifiCredentials& credentials);
    /// Forgets every network: writes the "no network" record.
    Status forget();
    /// Forgets one network; Status::not_found when it is not kept. Without
    /// the last one the store says "no network".
    Status forget(const char* ssid);

    /// A record was read or written.
    bool stored() const { return stored_; }
    /// The network chosen last; nullptr without a record or for "no network".
    /// Its strings live in this object (do not copy it).
    const interfaces::network::WifiCredentials* network() const;
    /// count() networks, the one chosen last first, for
    /// WifiManager::set_networks(); they change with save() and forget().
    const interfaces::network::WifiCredentials* networks() const { return credentials_.data(); }
    std::size_t                                 count() const { return stored_ ? count_ : 0; }
    std::size_t                                 capacity() const { return capacity_; }

    WifiCredentialStore(const WifiCredentialStore&)            = delete;
    WifiCredentialStore& operator=(const WifiCredentialStore&) = delete;

private:
    /// Writes the networks and, when there is room, the record that ends them.
    Status write_();
    /// Points credentials_ at the records' strings.
    void refresh_();

    interfaces::storage::IByteStorage&                             storage_;
    std::uint32_t                                                  address_;
    std::size_t                                                    capacity_;
    std::array<Record, kMaxNetworks>                               records_{};
    std::array<interfaces::network::WifiCredentials, kMaxNetworks> credentials_{};
    std::size_t                                                    count_  = 0;
    bool                                                           stored_ = false;
};

}  // namespace brick::core::network
