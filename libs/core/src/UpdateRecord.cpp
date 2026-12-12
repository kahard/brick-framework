#include "brick/core/update/UpdateRecord.h"

namespace brick::core::update
{

namespace
{
    constexpr std::uint8_t kVersion = 1;

    bool slot_valid(std::uint8_t slot)
    {
        return slot == UpdateRecord::kNoSlot || slot < 2U;
    }
}  // namespace

UpdateRecordStore::UpdateRecordStore(interfaces::storage::IByteStorage& storage, std::uint32_t address,
                                     std::size_t alignment)
    : store_(storage, address, kBytes, alignment)
{
}

Status UpdateRecordStore::load(UpdateRecord& record)
{
    record                     = UpdateRecord{};
    std::uint8_t bytes[kBytes] = {};
    std::size_t  size          = 0;
    const Status status        = store_.read(bytes, sizeof(bytes), size);
    if (status == Status::not_found || status == Status::no_memory)
        return Status::ok;
    if (!is_ok(status))
        return status;
    const auto state  = static_cast<UpdateState>(bytes[1]);
    const auto result = static_cast<UpdateResult>(bytes[6]);
    if (size != kBytes || bytes[0] != kVersion || bytes[1] > static_cast<std::uint8_t>(UpdateState::rolling_back)
        || bytes[6] > static_cast<std::uint8_t>(UpdateResult::failed) || !slot_valid(bytes[3]) || !slot_valid(bytes[4])
        || !slot_valid(bytes[5]))
        return Status::ok;
    record.state    = state;
    record.starts   = bytes[2];
    record.current  = bytes[3];
    record.next     = bytes[4];
    record.previous = bytes[5];
    record.result   = result;
    return Status::ok;
}

Status UpdateRecordStore::save(const UpdateRecord& record)
{
    const std::uint8_t bytes[kBytes] = { kVersion,
                                         static_cast<std::uint8_t>(record.state),
                                         record.starts,
                                         record.current,
                                         record.next,
                                         record.previous,
                                         static_cast<std::uint8_t>(record.result),
                                         0 };
    return store_.write(bytes, sizeof(bytes));
}

}  // namespace brick::core::update
