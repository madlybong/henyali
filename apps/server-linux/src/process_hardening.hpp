#pragma once

namespace henyali::server {

/// Applies OS-level enterprise hardening: disables core dumps and non-dumpable process state on Linux.
void apply_process_hardening() noexcept;

} // namespace henyali::server
