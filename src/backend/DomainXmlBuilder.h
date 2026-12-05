#pragma once
#include "core/VMHardwareConfig.h"
#include <QString>

namespace stellar::backend {

class DomainXmlBuilder {
public:
    static QString build(const stellar::core::VMHardwareConfig &cfg);
};

} // namespace stellar::backend
