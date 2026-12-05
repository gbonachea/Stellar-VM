#include "ui/VMDashboard.h"
#include "ui/StellarIcons.h"
#include <QListWidget>
#include <QVBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QHBoxLayout>
#include <QSignalBlocker>

using namespace stellar::core;

VMDashboard::VMDashboard(QWidget *parent) : QWidget(parent) {
    setObjectName("vmDashboard");
    setAttribute(Qt::WA_StyledBackground);
    setMinimumWidth(200);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(7, 7, 7, 7);
    auto *title = new QLabel(tr("Máquinas virtuales"), this);
    title->setStyleSheet("font-weight:600;padding:8px;");
    auto *top = new QHBoxLayout;
    top->addWidget(title, 1);
    auto *count = new QLabel("0", this);
    count->setObjectName("machineCount");
    count->setProperty("badge", true);
    top->addWidget(count);
    layout->addLayout(top);
    auto *search = new QLineEdit(this);
    search->setPlaceholderText(tr("Buscar VM…"));
    search->addAction(stellar::ui::icon(stellar::ui::Glyph::Search), QLineEdit::LeadingPosition);
    search->setClearButtonEnabled(true);
    search->setObjectName("machineSearch");
    layout->addWidget(search);
    m_list = new QListWidget(this);
    m_list->setObjectName("machines");
    connect(search, &QLineEdit::textChanged, this, [this](const QString &query) {
        for (int i = 0; i < m_list->count(); ++i) {
            auto *item = m_list->item(i);
            item->setHidden(!item->data(Qt::UserRole + 1).toString().contains(query, Qt::CaseInsensitive));
        }
        if (m_list->currentItem() && m_list->currentItem()->isHidden()) m_list->setCurrentItem(nullptr);
    });
    layout->addWidget(m_list, 1);

    connect(m_list, &QListWidget::itemSelectionChanged, this, [this]() {
        auto items = m_list->selectedItems();
        if (items.isEmpty()) { emit vmSelected(QString()); return; }
        emit vmSelected(items.first()->data(Qt::UserRole).toString());
    });
    connect(m_list, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) {
        if (item) emit vmActivated(item->data(Qt::UserRole).toString());
    });
}

void VMDashboard::setVms(const QVector<VMDefinition> &vms) {
    const QString prev = selectedUuid();
    const QSignalBlocker blocker(m_list);
    m_list->clear();
    findChild<QLabel *>("machineCount")->setText(QString::number(vms.size()));
    const auto query = findChild<QLineEdit *>("machineSearch")->text();
    for (const auto &vm : vms) {
        auto *item = new QListWidgetItem(m_list);
        item->setData(Qt::UserRole, vm.uuid);
        item->setData(Qt::UserRole + 1, vm.name);
        item->setToolTip(QString("UUID: %1").arg(vm.uuid));
        item->setSizeHint(QSize(0, 68));
        auto *row = new QWidget(m_list);
        auto *horizontal = new QHBoxLayout(row);
        horizontal->setContentsMargins(7, 3, 7, 3);
        auto *icon = new QLabel(row);
        icon->setPixmap(QIcon(":/icons/stellarvm.svg").pixmap(42, 42));
        horizontal->addWidget(icon);
        auto *text = new QVBoxLayout;
        text->setSpacing(3);
        auto *name = new QLabel(vm.name, row);
        name->setTextFormat(Qt::PlainText);
        name->setProperty("heading", true);
        text->addWidget(name);
        const auto symbol = vm.state == VmState::Running ? "▶" : vm.state == VmState::Paused ? "Ⅱ" : "⏻";
        auto *state = new QLabel(QString("%1  %2").arg(symbol, vmStateDisplayName(vm.state)), row);
        state->setProperty("badge", true);
        state->setProperty("state", vmStateToString(vm.state));
        text->addWidget(state, 0, Qt::AlignLeft);
        horizontal->addLayout(text, 1);
        row->setAttribute(Qt::WA_TransparentForMouseEvents);
        m_list->setItemWidget(item, row);
        item->setHidden(!vm.name.contains(query, Qt::CaseInsensitive));
    }
    if (!prev.isEmpty()) selectUuid(prev);
    if (selectedUuid() != prev) emit vmSelected(selectedUuid());
}

QString VMDashboard::selectedUuid() const {
    auto items = m_list->selectedItems();
    if (items.isEmpty()) return {};
    return items.first()->data(Qt::UserRole).toString();
}

void VMDashboard::selectUuid(const QString &uuid) {
    for (int i = 0; i < m_list->count(); ++i) {
        auto *item = m_list->item(i);
        if (!item->isHidden() && item->data(Qt::UserRole).toString() == uuid) {
            m_list->setCurrentItem(item);
            return;
        }
    }
}
