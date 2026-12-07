#pragma once

#include <string_view>

#include "borne/services/ServiceBase.hpp"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

namespace borne::services {

class LoggingService final : public ServiceBase
{
  public:
    LoggingService() = default;
    ~LoggingService() override;
    LoggingService(const LoggingService&) = delete;
    LoggingService& operator=(const LoggingService&) = delete;

    bool log(esp_log_level_t level, std::string_view tag, std::string_view message);

  protected:
    bool onInit() override;
    bool onStart() override;

  private:
    struct LogEntry
    {
        esp_log_level_t level = ESP_LOG_NONE;
        char tag[32]{};
        char message[192]{};
    };

    static void taskEntry(void* parameter);
    QueueHandle_t queue_ = nullptr;
    SemaphoreHandle_t stopped_ = nullptr;
    TaskHandle_t taskHandle_ = nullptr;
};

} // namespace borne::services