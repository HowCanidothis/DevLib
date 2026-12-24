#include "widgetssegmentedbuttons.h"

#include <QBoxLayout>
#include <QButtonGroup>
#include <QFrame>
#include <QPushButton>

#include <WidgetsModule/internal.hpp>

QButtonGroup* WidgetsSegmentedButtons::Create(QBoxLayout* layout, const QStringList& texts)
{
    Q_ASSERT(layout != nullptr);
    auto* plate = new QFrame();
    plate->setObjectName(QStringLiteral("SegmentedGroup")); // web.qss: the plate, the items and the dividers
    auto* row = new QHBoxLayout(plate);
    row->setContentsMargins(2, 2, 2, 2);
    row->setSpacing(0);

    auto* group = new QButtonGroup(plate);
    group->setExclusive(true);
    QVector<QFrame*> dividers; // dividers[i] lies between the buttons i and i + 1
    qint32 id = 0;
    for(const auto& text : texts) {
        if(id > 0) {
            auto* divider = new QFrame();
            divider->setObjectName(QStringLiteral("SegmentedDivider"));
            divider->setFixedSize(1, 16);
            row->addWidget(divider, 0, Qt::AlignVCenter);
            dividers.append(divider);
        }
        auto* button = new QPushButton(text);
        button->setObjectName(QString(text).remove(QLatin1Char(' ')));
        button->setCheckable(true);
        button->setCursor(Qt::PointingHandCursor);
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed); // the items share the width (flex-grow-1)
        // No extra tracking (R1-53): the Cloud segment tabs use letter-spacing normal; 0.9px read as spaced-out letters.
        row->addWidget(button, 1);
        group->addButton(button, id++);
    }

    // No divider next to the checked item (the web: .v-btn--active + .v-divider hidden, the divider before it is not drawn)
    auto updateDividers = [group, dividers] {
        const auto buttons = group->buttons();
        for(qint32 i = 0; i < dividers.size(); ++i) {
            dividers.at(i)->setVisible(!buttons.at(i)->isChecked() && !buttons.at(i + 1)->isChecked());
        }
    };
    QObject::connect(group, QOverload<QAbstractButton*, bool>::of(&QButtonGroup::buttonToggled), plate, [updateDividers](QAbstractButton*, bool) {
        updateDividers();
    });
    if(!group->buttons().isEmpty()) {
        group->buttons().constFirst()->setChecked(true);
    }
    updateDividers();

    layout->addWidget(plate);
    return group;
}
