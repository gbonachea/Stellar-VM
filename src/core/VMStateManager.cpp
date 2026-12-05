#include "core/VMStateManager.h"

namespace stellar::core {

VmState VMStateManager::fromLibvirtState(int state, int reason) {
    switch (state) {
    case VIR_DOMAIN_NOSTATE: return VmState::Unknown;
    case VIR_DOMAIN_RUNNING: return VmState::Running;
    case VIR_DOMAIN_BLOCKED: return VmState::Running;
    case VIR_DOMAIN_PAUSED: return VmState::Paused;
    case VIR_DOMAIN_SHUTDOWN: return VmState::ShuttingDown;
    case VIR_DOMAIN_SHUTOFF:
        return reason == VIR_DOMAIN_SHUTOFF_CRASHED ? VmState::Crashed : VmState::Shutoff;
    case VIR_DOMAIN_CRASHED: return VmState::Crashed;
    case VIR_DOMAIN_PMSUSPENDED: return VmState::Pmsuspended;
    default: return VmState::Unknown;
    }
}

} // namespace stellar::core
