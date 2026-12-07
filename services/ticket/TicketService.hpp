#pragma once

#include <cstdint>
#include <string>

#include "borne/services/ServiceBase.hpp"
#include "borne/services/printer/IPrinter.hpp"

namespace borne::services {

class TicketService final : public ServiceBase
{
public:
    explicit TicketService(IPrinter& printer);

    std::string issueTicket();

private:
    IPrinter& printer_;
    std::uint32_t nextNumber_{1};
};

} // namespace borne::services
