#pragma once

#include "borne/services/ServiceBase.hpp"
#include "borne/services/diagnostic/FaultDetection.hpp"
#include "borne/services/logging/LoggingService.hpp"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

namespace borne::services {

/**
 * @brief Processes fault samples and lifecycle events in a dedicated task.
 *
 * Initialize and configure the service before starting it. After startup, tasks
 * may submit samples concurrently; stop all producers before destruction. This
 * service is not intended for use from interrupt handlers.
 */
class DiagnosticService final : public ServiceBase
{
  public:
    /**
     * @brief Constructs the service with a shared logger.
     * @param loggingService Logger that must outlive this service and be started first.
     */
    explicit DiagnosticService(LoggingService& loggingService);

    /**
     * @brief Drains accepted samples and stops the diagnostic task.
     */
    ~DiagnosticService() override;

    /** @brief Diagnostic services cannot be copied. */
    DiagnosticService(const DiagnosticService&) = delete;

    /** @brief Diagnostic services cannot be copy-assigned. */
    DiagnosticService& operator=(const DiagnosticService&) = delete;

    /**
     * @brief Registers a fault after initialization and before startup.
     * @param definition Fault identifier, severity, and confirmation and recovery thresholds.
     * @return True if the definition was registered; false otherwise.
     */
    [[nodiscard]] bool registerFault(const diagnostic::FaultDefinition& definition);

    /**
     * @brief Sets the event callback after initialization and before startup.
     *
     * The callback runs in the diagnostic task and must be short and
     * non-blocking. Any bound object must outlive the service. An empty
     * delegate disables notifications.
     *
     * @param callback Delegate receiving each fault event.
     * @return True if the callback was set; false if configuration is not allowed.
     */
    [[nodiscard]] bool setFaultEventCallback(diagnostic::FaultDetection::EventCallback callback);

    /**
     * @brief Queues one fault or healthy sample after startup.
     *
     * An unknown fault identifier is reported by the worker when processed.
     *
     * @param id Registered fault identifier.
     * @param sourceId Identifier of the reporting source.
     * @param conditionPresent True for a fault sample; false for a healthy sample.
     * @return True if queued; false if the service is not started or the queue is full.
     */
    [[nodiscard]] bool reportFault(diagnostic::FaultId id, diagnostic::SourceId sourceId,
                                   bool conditionPresent);

  protected:
    /** @brief Creates the sample queue and worker completion semaphore. */
    bool onInit() override;

    /** @brief Starts the diagnostic task after initialization. */
    bool onStart() override;

  private:
    /** @brief Provides monotonic ESP-IDF uptime to the fault detector. */
    class EspClock final : public diagnostic::IClock
    {
      public:
        /** @brief Returns monotonic uptime in milliseconds. */
        std::uint64_t nowMs() const noexcept override;
    };

    /** @brief Queue item containing a fault sample or a worker stop request. */
    struct WorkItem
    {
        /** @brief Identifier of the fault being reported. */
        diagnostic::FaultId id{};

        /** @brief Identifier of the source reporting the sample. */
        diagnostic::SourceId sourceId{};

        /** @brief Whether the fault condition is present. */
        bool conditionPresent{};

        /** @brief Whether this item requests worker shutdown. */
        bool stop{};
    };

    /**
     * @brief Runs the diagnostic task and signals its completion.
     * @param parameter Pointer to the owning diagnostic service.
     */
    static void taskEntry(void* parameter);

    /** @brief Consumes samples and periodically processes fault deadlines. */
    void runThread();

    /** @brief Shared logger for the diagnostic heartbeat. */
    LoggingService& loggingService_;

    /** @brief Monotonic clock used by the detector and task. */
    EspClock clock_;

    /** @brief Fault lifecycle engine, accessed by the diagnostic task after startup. */
    diagnostic::FaultDetection faultDetection_{clock_};

    /** @brief Queue of accepted samples and the shutdown request. */
    QueueHandle_t queue_ = nullptr;

    /** @brief Signals that the diagnostic task has finished. */
    SemaphoreHandle_t stopped_ = nullptr;

    /** @brief Handle of the diagnostic task, or null before startup. */
    TaskHandle_t taskHandle_ = nullptr;
};

} // namespace borne::services