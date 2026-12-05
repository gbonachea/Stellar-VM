#include "utils/LibvirtError.h"
#include <libvirt/virterror.h>

namespace stellar::utils {

QString LibvirtError::lastError() {
    const char *msg = virGetLastErrorMessage();
    if (!msg || !*msg) {
        return QStringLiteral("Unknown libvirt error");
    }
    return QString::fromUtf8(msg).trimmed();
}

QString LibvirtError::message(const QString &context) {
    return context + ": " + lastError();
}

} // namespace stellar::utils
