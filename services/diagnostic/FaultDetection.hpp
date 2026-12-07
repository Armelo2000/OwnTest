#pragma once

#include "DiagnosticTypes.hpp"
#include "IClock.hpp"

#include <etl/delegate.h>

#include <array>
#include <cstddef>
#include <cstdint>

namespace borne::services::diagnostic {

/**
 * @brief Generic fault detection and lifecycle management.
 *
 * FaultDetection is independent of hardware, operating systems and
 * application-specific fault sources.
 *
 * External monitors report fault conditions using report().
 * This component manages:
 *
 * - Fault registration
 * - Consecutive fault sample counting
 * - Time-based fault confirmation
 * - Fault activation
 * - Fault acknowledgement
 * - Consecutive healthy sample counting
 * - Time-based fault recovery
 * - Fault reactivation
 *
 * Supports up to 64 registered faults.
 */
class FaultDetection final
{
    constexpr static std::size_t MaxFaults = 64;

  public:
    using EventCallback = etl::delegate<void(const FaultEvent& event)>;

    /**
     * @brief Constructs the fault detection component.
     *
     * @param clock Monotonic clock implementation.
     */
    explicit FaultDetection(IClock& clock) noexcept;

    /**
     * @brief Registers a fault definition.
     *
     * @param definition Fault configuration.
     * @return true if registration succeeds.
     */
    [[nodiscard]]
    bool registerFault(const FaultDefinition& definition) noexcept;

    /**
     * @brief Reports a fault condition.
     *
     * Each call represents one new sample.
     *
     * Consecutive fault samples are counted when conditionPresent is true.
     * Consecutive healthy samples are counted when conditionPresent is false.
     *
     * @param id Fault identifier.
     * @param sourceId Reporting source identifier.
     * @param conditionPresent True if the fault condition is present.
     * @return true if the fault exists and the sample is accepted.
     */
    [[nodiscard]]
    bool report(FaultId id, SourceId sourceId, bool conditionPresent) noexcept;

    /**
     * @brief Processes pending fault confirmation and recovery.
     *
     * Call periodically from the diagnostic processing context.
     */
    void process() noexcept;

    /**
     * @brief Acknowledges a fault.
     *
     * Acknowledgement is independent of fault recovery.
     * A fault may remain active after acknowledgement.
     *
     * @param id Fault identifier.
     * @return true if acknowledgement succeeds.
     */
    [[nodiscard]]
    bool acknowledge(FaultId id) noexcept;

    /**
     * @brief Gets the runtime record of a fault.
     *
     * @param id Fault identifier.
     * @param output Destination record.
     * @return true if the fault exists.
     */
    [[nodiscard]]
    bool getFault(FaultId id, FaultRecord& output) const noexcept;

    /**
     * @brief Returns the number of registered faults.
     */
    [[nodiscard]]
    std::size_t getRegisteredFaultCount() const noexcept;

    /**
     * @brief Returns the number of active or recovering faults.
     */
    [[nodiscard]]
    std::size_t getActiveFaultCount() const noexcept;

    /**
     * @brief Sets the fault event callback.
     *
     * The callback should be short and non-blocking.
     *
     * @param callback Callback delegate. Empty delegate disables notifications.
     */
    void setEventCallback(EventCallback callback) noexcept;

  private:
    struct Entry
    {
        FaultDefinition definition{};
        FaultRecord record{};

        std::uint64_t faultStartMs{};
        std::uint64_t recoveryStartMs{};

        bool used{false};
        bool faultTimerStarted{false};
        bool recoveryTimerStarted{false};
    };

    /**
     * @brief Finds a registered fault.
     */
    [[nodiscard]]
    Entry* find(FaultId id) noexcept;

    /**
     * @brief Finds a registered fault.
     */
    [[nodiscard]]
    const Entry* find(FaultId id) const noexcept;

    /**
     * @brief Handles a new fault sample.
     */
    void handleFaultSample(Entry& entry, std::uint64_t now) noexcept;

    /**
     * @brief Starts a new fault confirmation period.
     */
    void startFaultConfirmation(Entry& entry, std::uint64_t now) noexcept;

    /**
     * @brief Handles a new healthy sample.
     */
    void handleHealthySample(Entry& entry, std::uint64_t now) noexcept;

    /**
     * @brief Starts fault recovery.
     */
    void startRecovery(Entry& entry, std::uint64_t now) noexcept;

    /**
     * @brief Processes confirmation and recovery deadlines.
     */
    void processEntry(Entry& entry, std::uint64_t now) noexcept;

    /**
     * @brief Checks whether the fault confirmation conditions are met.
     */
    void tryConfirmFault(Entry& entry, std::uint64_t now) noexcept;

    /**
     * @brief Checks whether fault recovery conditions are met.
     */
    void tryConfirmRecovery(Entry& entry, std::uint64_t now) noexcept;

    /**
     * @brief Checks whether a duration has elapsed.
     *
     * Unsigned subtraction supports monotonic counter wraparound.
     */
    [[nodiscard]]
    static bool elapsed(std::uint64_t now, std::uint64_t start, std::uint32_t durationMs) noexcept;

    /**
     * @brief Safely increments a counter without overflow.
     */
    static void incrementSample(std::uint32_t& value) noexcept;

    /**
     * @brief Checks whether a fault is active or recovering.
     */
    [[nodiscard]]
    static bool isActive(FaultState state) noexcept;

    /**
     * @brief Emits a fault lifecycle event.
     */
    void emit(const Entry& entry, FaultEventType type) noexcept;

  private:
    IClock& clock_;

    std::array<Entry, MaxFaults> entries_{};

    EventCallback eventCallback_{};
};

} // namespace borne::services::diagnostic