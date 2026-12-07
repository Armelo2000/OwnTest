#pragma once

#include <cstdint>
#include "borne/services/diagnostic/DiagnosticTypes.hpp"

namespace borne::services::diagnostic {

class IDiagnosticService {
public:
	virtual ~IDiagnosticService() = default;

	virtual void initialize() = 0;
	virtual void shutdown() = 0;

	virtual DiagnosticResult runSelfTest() = 0;
	virtual DiagnosticResult getCurrentStatus() const = 0;

	virtual bool clearFaults() = 0;
};

} // namespace borne::services::diagnostic

