
#pragma once

#include "borne/services/ServiceBase.hpp"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace borne::services {

    class PersistStorageService : public ServiceBase {
    public:
        PersistStorageService() = default;
        ~PersistStorageService() override;
        PersistStorageService(const PersistStorageService&) = delete;
        PersistStorageService& operator=(const PersistStorageService&) = delete;

    protected:
        bool onInit() override;
        bool onStart() override;

    private:
        static void taskEntry(void* parameter);
        TaskHandle_t taskHandle_ = nullptr;
    };
} // namespace borne::services