#pragma once

namespace borne::services {

class IService
{
public:
    virtual ~IService() = default;

    virtual bool init() = 0;
    virtual bool start() = 0;
};

} // namespace borne::services
