#pragma once

#include <cstdint>

namespace borne::services::diagnostic {

/**
 * @brief Provides monotonic time to the diagnostic core.
 */
class IClock
{
  public:
    virtual ~IClock() = default;

    /**
     * @brief Returns monotonic uptime in milliseconds.
     */
    [[nodiscard]]
    virtual std::uint64_t nowMs() const noexcept = 0;
};

} // namespace borne::services::diagnostic