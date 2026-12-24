#include "process_hardening.hpp"

#ifdef __linux__
#include <sys/prctl.h>
#include <sys/resource.h>
#endif

namespace henyali::server {

void apply_process_hardening() noexcept {
#ifdef __linux__
    const struct rlimit zero_lim{0, 0};
    ::setrlimit(RLIMIT_CORE, &zero_lim);
    ::prctl(PR_SET_DUMPABLE, 0, 0, 0, 0);
#endif
}

} // namespace henyali::server
