#include <QtTest/QtTest>
#include "core/VMDefinition.h"
#include "core/VMHardwareConfig.h"

class VmDefinitionTest : public QObject {
    Q_OBJECT
private slots:
    void stateToString() {
        QCOMPARE(stellar::core::vmStateToString(stellar::core::VmState::Running), QString("running"));
        QCOMPARE(stellar::core::vmStateToString(stellar::core::VmState::Shutoff), QString("shutoff"));
    }
    void diskFormatRoundTrip() {
        QCOMPARE(stellar::core::diskFormatToString(stellar::core::DiskFormat::Qcow2), QString("qcow2"));
        QCOMPARE(stellar::core::diskFormatFromString("raw"), stellar::core::DiskFormat::Raw);
    }
};

QTEST_MAIN(VmDefinitionTest)
#include "test_vmdefinition.moc"
