#include "core/VMDefinition.h"
#include <QObject>

namespace stellar::core {

QString vmStateToString(VmState state) {
    switch (state) {
    case VmState::Shutoff: return "shutoff";
    case VmState::Running: return "running";
    case VmState::Paused: return "paused";
    case VmState::Saved: return "saved";
    case VmState::ShuttingDown: return "shutting-down";
    case VmState::Crashed: return "crashed";
    case VmState::Pmsuspended: return "pmsuspended";
    case VmState::Unknown: return "unknown";
    }
    return "unknown";
}

QString vmStateDisplayName(VmState state) {
    switch (state) {
    case VmState::Shutoff: return QObject::tr("Apagada");
    case VmState::Running: return QObject::tr("Ejecutándose");
    case VmState::Paused: return QObject::tr("Pausada");
    case VmState::Saved: return QObject::tr("Estado guardado");
    case VmState::ShuttingDown: return QObject::tr("Apagándose");
    case VmState::Crashed: return QObject::tr("Error");
    case VmState::Pmsuspended: return QObject::tr("Suspendida");
    case VmState::Unknown: return QObject::tr("Desconocido");
    }
    return QObject::tr("Desconocido");
}

} // namespace stellar::core
