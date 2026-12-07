#pragma once
#include "borne/services/IService.hpp"

namespace borne::services {

    class ServiceBase: public IService {
    public:
        ServiceBase() = default;

        bool init() final;
        bool start() final;
    
    protected:
        virtual bool onInit();
        virtual bool onStart();
      
    };
} // namespace borne::services