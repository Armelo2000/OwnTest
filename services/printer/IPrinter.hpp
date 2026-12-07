#pragma once

#include <string>

namespace borne::services {

class IPrinter
{
public:
    virtual ~IPrinter() = default;
    virtual bool print(const std::string& text) = 0;
};

} // namespace borne::services
