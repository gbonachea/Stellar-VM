#pragma once
#include "core/VMDefinition.h"
#include <libvirt/libvirt.h>

namespace stellar::core {

class VMStateManager {
public:
    static VmState fromLibvirtState(int state, int reason);
};

} // namespace stellar::core
