#pragma once
#include "core/VMHardwareConfig.h"
#include <QDateTime>
#include <QString>

namespace stellar::core {

enum class VmState {
    Shutoff,
    Running,
    Paused,
    Saved,
    ShuttingDown,
    Crashed,
    Pmsuspended,
    Unknown
};

QString vmStateToString(VmState state);
QString vmStateDisplayName(VmState state);

struct VMDefinition {
    QString uuid;
    QString name;
    VmState state = VmState::Unknown;
    bool persistent = false;
    bool active = false;
    bool hasManagedSave = false;
    bool usesDefaultNetwork = false;
    VMHardwareConfig hardware;
    QString domainXml; // last known XML
};

} // namespace stellar::core
