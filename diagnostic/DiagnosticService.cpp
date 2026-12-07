#include "borne/services/diagnostic/DiagnosticService.hpp"

#include <cinttypes>

#include "esp_log.h"
#include "esp_timer.h"

namespace borne::services {

namespace {
constexpr const char* Tag = "DIAGNOSTIC";
constexpr std::uint64_t HeartbeatIntervalMs = 1000;
constexpr TickType_t PollTicks = pdMS_TO_TICKS(100) > 0 ? pdMS_TO_TICKS(100) : 1;
} // namespace

DiagnosticService::DiagnosticService(LoggingService& loggingService)
    : loggingService_(loggingService)
{
}

std::uint64_t DiagnosticService::EspClock::nowMs() const noexcept
{
    return static_cast<std::uint64_t>(esp_timer_get_time() / 1000);
}

DiagnosticService::~DiagnosticService()
{
    if (taskHandle_ != nullptr) {
        const WorkItem stop{.stop = true};
        xQueueSend(queue_, &stop, portMAX_DELAY);
        xSemaphoreTake(stopped_, portMAX_DELAY);
    }
    if (queue_ != nullptr) {
        vQueueDelete(queue_);
    }
    if (stopped_ != nullptr) {
        vSemaphoreDelete(stopped_);
    }
}

bool DiagnosticService::registerFault(const diagnostic::FaultDefinition& definition)
{
    if (queue_ == nullptr || taskHandle_ != nullptr) {
        ESP_LOGE(Tag, "Register faults after initialization and before startup");
        return false;
    }
    if (!faultDetection_.registerFault(definition)) {
        ESP_LOGE(Tag, "Invalid, duplicate or excessive fault definition: %" PRIu32, definition.id);
        return false;
    }
    return true;
}

bool DiagnosticService::setFaultEventCallback(diagnostic::FaultDetection::EventCallback callback)
{
    if (queue_ == nullptr || taskHandle_ != nullptr) {
        ESP_LOGE(Tag, "Set the callback after initialization and before startup");
        return false;
    }
    faultDetection_.setEventCallback(callback);
    return true;
}

bool DiagnosticService::reportFault(diagnostic::FaultId id, diagnostic::SourceId sourceId,
                                    bool conditionPresent)
{
    if (taskHandle_ == nullptr) {
        ESP_LOGE(Tag, "Diagnostic service is not started");
        return false;
    }
    const WorkItem sample{.id = id, .sourceId = sourceId, .conditionPresent = conditionPresent};
    if (xQueueSend(queue_, &sample, 0) != pdPASS) {
        ESP_LOGW(Tag, "Diagnostic queue is full; sample was not queued");
        return false;
    }
    return true;
}

bool DiagnosticService::onInit()
{
    if (queue_ != nullptr) {
        return true;
    }
    queue_ = xQueueCreate(32, sizeof(WorkItem));
    if (queue_ == nullptr) {
        ESP_LOGE(Tag, "Failed to create diagnostic queue");
        return false;
    }
    stopped_ = xSemaphoreCreateBinary();
    if (stopped_ == nullptr) {
        ESP_LOGE(Tag, "Failed to create worker completion semaphore");
        vQueueDelete(queue_);
        queue_ = nullptr;
        return false;
    }
    return true;
}

bool DiagnosticService::onStart()
{
    if (taskHandle_ != nullptr) {
        return true;
    }
    if (queue_ == nullptr) {
        ESP_LOGE(Tag, "Initialize the diagnostic service before starting it");
        return false;
    }
    if (xTaskCreate(taskEntry, "diagnostic", 4096, this, 1, &taskHandle_) != pdPASS) {
        ESP_LOGE(Tag, "Failed to create service task");
        return false;
    }
    return true;
}

void DiagnosticService::taskEntry(void* parameter)
{
    auto& service = *static_cast<DiagnosticService*>(parameter);
    service.runThread();
    xSemaphoreGive(service.stopped_);
    vTaskDelete(nullptr);
}

void DiagnosticService::runThread()
{
    std::uint64_t lastHeartbeat = clock_.nowMs();
    while (true) {
        WorkItem sample;
        if (xQueueReceive(queue_, &sample, PollTicks) == pdPASS) {
            if (sample.stop) {
                break;
            }
            if (!faultDetection_.report(sample.id, sample.sourceId, sample.conditionPresent)) {
                ESP_LOGE(Tag, "Sample for unknown fault: %" PRIu32, sample.id);
            }
        }
        faultDetection_.process();
        const std::uint64_t now = clock_.nowMs();
        if (now - lastHeartbeat >= HeartbeatIntervalMs) {
            (void)loggingService_.log(ESP_LOG_INFO, Tag, "Service running");
            lastHeartbeat = now;
        }
    }
}

} // namespace borne::services