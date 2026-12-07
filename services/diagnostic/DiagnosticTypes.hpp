#pragma once

#include <cstdint>

namespace borne::services::diagnostic {

using FaultId = std::uint32_t;
using SourceId = std::uint16_t;

/**
 * @brief Fault severity levels.
 */
enum class DiagnosticSeverity : std::uint8_t {
    Info = 0,
    Warning,
    Error,
    Critical,
};

/**
 * @brief Fault lifecycle states.
 */
enum class FaultState : std::uint8_t { Inactive, Pending, Active, Recovering, Recovered };

/**
 * @brief Fault lifecycle events.
 */
enum class FaultEventType : std::uint8_t {
    Detected,
    Confirmed,
    Activated,
    Acknowledged,
    RecoveryStarted,
    Recovered,
    Reactivated
};

/**
 * @brief Generic fault configuration.
 */
struct FaultDefinition
{
    FaultId id{};
    DiagnosticSeverity severity{DiagnosticSeverity::Info};

    /** Minimum time before confirming a detected fault. */
    std::uint32_t confirmationTimeMs{0};

    /** Minimum number of consecutive fault samples before confirmation. */
    std::uint32_t confirmationSamples{1};

    /** Minimum time before confirming fault recovery. */
    std::uint32_t recoveryTimeMs{0};

    /** Minimum number of consecutive healthy samples before recovery. */
    std::uint32_t recoverySamples{1};

    /** Whether the fault requires acknowledgement. */
    bool acknowledgementRequired{false};
};

/**
 * @brief Runtime information associated with a fault.
 */
struct FaultRecord
{
    FaultId id{};
    SourceId sourceId{};

    DiagnosticSeverity severity{DiagnosticSeverity::Info};
    FaultState state{FaultState::Inactive};

    std::uint64_t firstOccurrenceMs{};
    std::uint64_t lastOccurrenceMs{};
    std::uint64_t lastRecoveryMs{};
    std::uint64_t acknowledgementTimeMs{};

    std::uint32_t occurrenceCount{};
    std::uint32_t recoveryCount{};

    std::uint32_t faultSamples{};
    std::uint32_t healthySamples{};

    bool acknowledged{false};
    bool conditionPresent{false};
};

/**
 * @brief Fault lifecycle event.
 */
struct FaultEvent
{
    FaultId faultId{};
    SourceId sourceId{};

    FaultEventType type{FaultEventType::Detected};
    DiagnosticSeverity severity{DiagnosticSeverity::Info};

    std::uint64_t timestampMs{};
};

} // namespace borne::services::diagnostic
