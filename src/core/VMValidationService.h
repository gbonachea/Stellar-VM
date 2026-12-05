#pragma once
#include "backend/HostCapabilityService.h"
#include "core/VMHardwareConfig.h"
#include <QStringList>

namespace stellar::core {

struct ValidationResult {
    bool ok = true;
    QStringList errors;
    QStringList warnings;
    void addError(const QString &e) { ok = false; errors << e; }
    void addWarning(const QString &w) { warnings << w; }
};

class VMValidationService {
public:
    ValidationResult validate(const VMHardwareConfig &cfg, const stellar::backend::HostCapabilities &caps, bool nameExists) const;
};

} // namespace stellar::core
