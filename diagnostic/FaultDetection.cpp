#include "borne/services/diagnostic/FaultDetection.hpp"

namespace borne::services::diagnostic {

FaultDetection::FaultDetection(IClock& clock) noexcept : clock_{clock}
{
}

bool FaultDetection::registerFault(const FaultDefinition& definition) noexcept
{
    if (definition.id == 0 || definition.confirmationSamples == 0 ||
        definition.recoverySamples == 0 || find(definition.id) != nullptr) {
        return false;
    }
    for (auto& entry : entries_) {
        if (!entry.used) {
            entry.definition = definition;
            entry.record.id = definition.id;
            entry.record.severity = definition.severity;
            entry.record.state = FaultState::Inactive;
            entry.used = true;
            return true;
        }
    }
    return false;
}

bool FaultDetection::report(FaultId id, SourceId sourceId, bool conditionPresent) noexcept
{
    Entry* entry = find(id);
    if (entry == nullptr) {
        return false;
    }
    const std::uint64_t now = clock_.nowMs();
    entry->record.sourceId = sourceId;
    if (conditionPresent) {
        handleFaultSample(*entry, now);
    } else {
        handleHealthySample(*entry, now);
    }
    return true;
}

void FaultDetection::process() noexcept
{
    const std::uint64_t now = clock_.nowMs();
    for (auto& entry : entries_) {
        if (!entry.used) {
            continue;
        }
        processEntry(entry, now);
    }
}

bool FaultDetection::acknowledge(FaultId id) noexcept
{
    Entry* entry = find(id);
    if (entry == nullptr || !isActive(entry->record.state) || entry->record.acknowledged ||
        !entry->definition.acknowledgementRequired) {
        return false;
    }
    entry->record.acknowledged = true;
    entry->record.acknowledgementTimeMs = clock_.nowMs();
    emit(*entry, FaultEventType::Acknowledged);
    return true;
}

bool FaultDetection::getFault(FaultId id, FaultRecord& output) const noexcept
{
    const Entry* entry = find(id);
    if (entry == nullptr) {
        return false;
    }
    output = entry->record;
    return true;
}

std::size_t FaultDetection::getRegisteredFaultCount() const noexcept
{
    std::size_t count = 0;
    for (const auto& entry : entries_) {
        if (entry.used) {
            ++count;
        }
    }
    return count;
}

std::size_t FaultDetection::getActiveFaultCount() const noexcept
{
    std::size_t count = 0;
    for (const auto& entry : entries_) {
        if (entry.used && isActive(entry.record.state)) {
            ++count;
        }
    }
    return count;
}

void FaultDetection::setEventCallback(EventCallback callback) noexcept
{
    eventCallback_ = callback;
}

FaultDetection::Entry* FaultDetection::find(FaultId id) noexcept
{
    for (auto& entry : entries_) {
        if (entry.used && entry.definition.id == id) {
            return &entry;
        }
    }
    return nullptr;
}

const FaultDetection::Entry* FaultDetection::find(FaultId id) const noexcept
{
    for (const auto& entry : entries_) {
        if (entry.used && entry.definition.id == id) {
            return &entry;
        }
    }
    return nullptr;
}

void FaultDetection::handleFaultSample(Entry& entry, std::uint64_t now) noexcept
{
    entry.record.conditionPresent = true;
    entry.record.healthySamples = 0;
    entry.recoveryTimerStarted = false;
    switch (entry.record.state) {
    case FaultState::Inactive:
    case FaultState::Recovered: {
        startFaultConfirmation(entry, now);
        break;
    }
    case FaultState::Pending: {
        incrementSample(entry.record.faultSamples);
        break;
    }
    case FaultState::Recovering: {
        entry.record.state = FaultState::Active;
        entry.record.faultSamples = 0;
        entry.record.healthySamples = 0;
        emit(entry, FaultEventType::Reactivated);
        break;
    }
    case FaultState::Active:
    default:
        break;
    }
}

void FaultDetection::startFaultConfirmation(Entry& entry, std::uint64_t now) noexcept
{
    entry.record.state = FaultState::Pending;
    entry.record.faultSamples = 1;
    entry.record.healthySamples = 0;
    entry.record.acknowledged = false;
    entry.record.acknowledgementTimeMs = 0;
    entry.faultStartMs = now;
    entry.faultTimerStarted = true;
    if (entry.record.occurrenceCount == 0) {
        entry.record.firstOccurrenceMs = now;
    }
    entry.record.lastOccurrenceMs = now;
    incrementSample(entry.record.occurrenceCount);
    emit(entry, FaultEventType::Detected);
    tryConfirmFault(entry, now);
}

void FaultDetection::handleHealthySample(Entry& entry, std::uint64_t now) noexcept
{
    entry.record.conditionPresent = false;
    entry.record.faultSamples = 0;
    entry.faultTimerStarted = false;
    switch (entry.record.state) {
    case FaultState::Pending: {
        // Fault disappeared before confirmation.
        entry.record.state = FaultState::Inactive;
        entry.record.healthySamples = 1;
        break;
    }
    case FaultState::Active: {
        startRecovery(entry, now);
        break;
    }
    case FaultState::Recovering: {
        incrementSample(entry.record.healthySamples);
        break;
    }
    case FaultState::Inactive:
    case FaultState::Recovered:
    default:
        break;
    }
}

void FaultDetection::startRecovery(Entry& entry, std::uint64_t now) noexcept
{
    entry.record.state = FaultState::Recovering;
    entry.record.healthySamples = 1;
    entry.recoveryStartMs = now;
    entry.recoveryTimerStarted = true;
    emit(entry, FaultEventType::RecoveryStarted);
    tryConfirmRecovery(entry, now);
}

void FaultDetection::processEntry(Entry& entry, std::uint64_t now) noexcept
{
    if (entry.record.state == FaultState::Pending) {
        tryConfirmFault(entry, now);
    } else if (entry.record.state == FaultState::Recovering) {
        tryConfirmRecovery(entry, now);
    }
}

void FaultDetection::tryConfirmFault(Entry& entry, std::uint64_t now) noexcept
{
    if (entry.record.state != FaultState::Pending) {
        return;
    }
    const bool samplesConfirmed = entry.record.faultSamples >= entry.definition.confirmationSamples;
    const bool timeConfirmed =
        !entry.faultTimerStarted ||
        elapsed(now, entry.faultStartMs, entry.definition.confirmationTimeMs);
    if (samplesConfirmed && timeConfirmed) {
        entry.record.state = FaultState::Active;
        entry.faultTimerStarted = false;
        emit(entry, FaultEventType::Confirmed);
        emit(entry, FaultEventType::Activated);
    }
}

void FaultDetection::tryConfirmRecovery(Entry& entry, std::uint64_t now) noexcept
{
    if (entry.record.state != FaultState::Recovering) {
        return;
    }
    const bool samplesConfirmed = entry.record.healthySamples >= entry.definition.recoverySamples;
    const bool timeConfirmed = !entry.recoveryTimerStarted ||
                               elapsed(now, entry.recoveryStartMs, entry.definition.recoveryTimeMs);
    if (samplesConfirmed && timeConfirmed) {
        entry.record.state = FaultState::Recovered;
        entry.recoveryTimerStarted = false;
        entry.record.lastRecoveryMs = now;
        incrementSample(entry.record.recoveryCount);
        emit(entry, FaultEventType::Recovered);
    }
}

bool FaultDetection::elapsed(std::uint64_t now, std::uint64_t start,
                             std::uint32_t durationMs) noexcept
{
    return (now - start) >= durationMs;
}

void FaultDetection::incrementSample(std::uint32_t& value) noexcept
{
    if (value < UINT32_MAX) {
        ++value;
    }
}

bool FaultDetection::isActive(FaultState state) noexcept
{
    return state == FaultState::Active || state == FaultState::Recovering;
}

void FaultDetection::emit(const Entry& entry, FaultEventType type) noexcept
{
    if (!eventCallback_.is_valid()) {
        return;
    }
    const FaultEvent event{.faultId = entry.record.id,
                           .sourceId = entry.record.sourceId,
                           .type = type,
                           .severity = entry.record.severity,
                           .timestampMs = clock_.nowMs()};
    eventCallback_(event);
}

} // namespace borne::services::diagnostic
