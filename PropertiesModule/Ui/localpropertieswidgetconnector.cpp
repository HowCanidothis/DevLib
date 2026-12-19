#include "localpropertieswidgetconnector.h"

#include <QCheckBox>
#include <QLineEdit>
#include <QTextEdit>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QComboBox>
#include <QRadioButton>
#include <QLabel>
#include <QDateTimeEdit>
#include <QMenu>
#include <QSlider>
#include <QPushButton>
#include <QAbstractButton>
#include <QFileDialog>
#include <QPointer>
#include <QKeyEvent>

#include <WidgetsModule/internal.hpp>

#include "styleutils.h"

void LocalPropertiesWidgetConnectorBase::Update()
{
    m_widgetSetter();
}

LocalPropertiesSliderConnector::LocalPropertiesSliderConnector(LocalPropertyDouble* property, QSlider* slider)
    : Super([slider, property]{
                slider->setValue(property->Native() * 100.0);
            },
            [property, slider]{
                *property = double(slider->value()) / 100.0;
            }, slider
    )
{
    slider->setRange(0,100);
    property->OnChanged.Connect(CONNECTION_DEBUG_LOCATION, [this]{
        m_widgetSetter();
    }).MakeSafe(m_dispatcherConnections);

    m_connections.connect(slider, &QSlider::valueChanged, [this]{
        m_propertySetter();
    });
}

LocalPropertiesWidgetConnectorBase::LocalPropertiesWidgetConnectorBase(const FAction& widgetSetter, const FAction& propertySetter, QWidget* w)
    : m_widgetSetter([this, widgetSetter](){
        if(!m_ignorePropertyChange) {
            guards::LambdaGuard guard([this]{ m_ignoreWidgetChange = false; }, [this] { m_ignoreWidgetChange = true; } );
            widgetSetter();
        }
    })
    , m_propertySetter([this, propertySetter, widgetSetter]{
        if(!m_ignoreWidgetChange) {
            if(ForceDisabled) {
                guards::LambdaGuard guard2([this]{ m_ignoreWidgetChange = false; }, [this] { m_ignoreWidgetChange = true; } );
                widgetSetter();
                return;
            }
            guards::LambdaGuard guard([this]{ m_ignorePropertyChange = false; }, [this] { m_ignorePropertyChange = true; } );
            OnAboutToBeChanged();
            propertySetter();
            guards::LambdaGuard guard2([this]{ m_ignoreWidgetChange = false; }, [this] { m_ignoreWidgetChange = true; } );
            widgetSetter();
        }
    })
    , m_ignorePropertyChange(false)
    , m_ignoreWidgetChange(false)
{
    m_widgetSetter();

    if(w != nullptr) {
        ForceDisabled.Connect(CDL, [w](bool forceDisabled) {
            WidgetWrapper(w).ApplyStyleProperty(WidgetProperties::ForceDisabled, forceDisabled);
        }).MakeSafe(m_dispatcherConnections);
    }
}

LocalPropertiesMenuLabelConnector::LocalPropertiesMenuLabelConnector(LocalPropertyString* property, QMenu* menu)
    : Super([menu, property]{
        menu->setTitle(*property);
    }, []{})
{
    property->GetDispatcher().Connect(CONNECTION_DEBUG_LOCATION, [this]{
        m_widgetSetter();
    }).MakeSafe(m_dispatcherConnections);
}

LocalPropertiesCheckBoxConnector::LocalPropertiesCheckBoxConnector(LocalPropertyBool* property, QCheckBox* checkBox)
    : Super([checkBox, property]{
                WidgetCheckBoxWrapper(checkBox).WidgetChecked() = property->Native();
            },
            [property, checkBox]{
                *property = checkBox->isChecked();
            }, checkBox
    )
{
    property->OnChanged.Connect(CONNECTION_DEBUG_LOCATION, [this]{
        m_widgetSetter();
    }).MakeSafe(m_dispatcherConnections);

    WidgetCheckBoxWrapper(checkBox).WidgetChecked().OnChanged.Connect(CONNECTION_DEBUG_LOCATION, [this]{
        m_propertySetter();
    }).MakeSafe(m_dispatcherConnections);
}

LocalPropertiesCheckBoxConnector::LocalPropertiesCheckBoxConnector(LocalPropertyInt* property, QCheckBox* checkBox)
    : Super([checkBox, property]{
                checkBox->setCheckState((Qt::CheckState)property->Native());
            },
            [property, checkBox]{
                *property = checkBox->checkState();
            }, checkBox
    )
{
    checkBox->setTristate(true);
    property->OnChanged.Connect(CONNECTION_DEBUG_LOCATION, [this]{
        m_widgetSetter();
    }).MakeSafe(m_dispatcherConnections);

    m_connections.connect(checkBox, &QCheckBox::stateChanged, [this]{
        m_propertySetter();
    });
}

LocalPropertiesCheckBoxConnector::LocalPropertiesCheckBoxConnector(LocalPropertyBool* property, class WidgetsSwitchLayout* l)
    : Super([l, property]{
                l->IsOn = property->Native();
            },
            [property, l]{
                *property = l->IsOn;
            }
    )
{
    property->OnChanged.Connect(CONNECTION_DEBUG_LOCATION, [this]{
        m_widgetSetter();
    }).MakeSafe(m_dispatcherConnections);

    l->IsOn.OnChanged.Connect(CONNECTION_DEBUG_LOCATION, [this]{
        m_propertySetter();
    }).MakeSafe(m_dispatcherConnections);
}

LocalPropertiesCheckBoxConnector::LocalPropertiesCheckBoxConnector(LocalPropertyString* property, QCheckBox* checkBox)
    : Super([checkBox, property]{
                WidgetCheckBoxWrapper(checkBox).WidgetText()->SetTranslationHandler(TR(property->Native(), property));
            },
            [property, checkBox]{
                *property = checkBox->text();
            }
    )
{
    property->OnChanged.Connect(CONNECTION_DEBUG_LOCATION, [this](){
        m_widgetSetter();
    }).MakeSafe(m_dispatcherConnections);

    WidgetCheckBoxWrapper(checkBox).WidgetText()->OnChanged.Connect(CONNECTION_DEBUG_LOCATION, [this]{
        m_propertySetter();
    }).MakeSafe(m_dispatcherConnections);
}

LocalPropertiesLineEditConnector::LocalPropertiesLineEditConnector(LocalProperty<QString>* property, WidgetsLineEditLayout* lineEdit, bool reactive)
    : LocalPropertiesLineEditConnector(property, lineEdit->lineEdit(), reactive)
{}

LocalPropertiesLineEditConnector::LocalPropertiesLineEditConnector(LocalProperty<QString>* property, QLineEdit* lineEdit, bool reactive)
    : Super([lineEdit, property](){
               if(lineEdit->text() != *property) {
                   lineEdit->setText(*property);
               }
            },
            [lineEdit, property](){
               *property = lineEdit->text();
            }, lineEdit
    )
{
    property->GetDispatcher().Connect(CONNECTION_DEBUG_LOCATION, [this]{
        m_widgetSetter();
    }).MakeSafe(m_dispatcherConnections);

    if(reactive){
        m_textChanged = new DelayedCallObject(250);
        m_connections.connect(lineEdit, &QLineEdit::textChanged, [this]{
            if(!m_ignoreWidgetChange) {
                m_textChanged->Call(CONNECTION_DEBUG_LOCATION, [this]{ m_propertySetter(); });
            }
        });
        // Commit right away when editing ends: the delayed write can be lost if the editor is rebound or rebuilt within the delay
        m_connections.connect(lineEdit, &QLineEdit::editingFinished, [this]{
            if(!m_ignoreWidgetChange) {
                m_propertySetter();
            }
        });
    } else {
        m_connections.connect(lineEdit, &QLineEdit::editingFinished, [this](){
            m_propertySetter();
        });
    }
}

LocalPropertiesPushButtonConnector::LocalPropertiesPushButtonConnector(Dispatcher* dispatcher, QAbstractButton* button)
    : Super([]{}, [dispatcher]{ dispatcher->Invoke(); }, button)
{
    m_connections.connect(button, &QPushButton::clicked, [this](){
        m_propertySetter();
    });
}

LocalPropertiesPushButtonConnector::LocalPropertiesPushButtonConnector(class QAbstractButton* button, const FAction& onClicked)
    : Super([]{}, onClicked, button)
{
    m_connections.connect(button, &QPushButton::clicked, [this](){
        m_propertySetter();
    });
}

LocalPropertiesPushButtonConnector::LocalPropertiesPushButtonConnector(LocalPropertyBool* checkedProperty, QAbstractButton* button)
    : Super([button,checkedProperty]{
                button->setChecked(*checkedProperty);
            }, [button,checkedProperty]{
                *checkedProperty = button->isChecked();
            }, button)
{
    Q_ASSERT(button->isCheckable());

    checkedProperty->GetDispatcher().Connect(CONNECTION_DEBUG_LOCATION, [this]{
        m_widgetSetter();
    }).MakeSafe(m_dispatcherConnections);

    m_connections.connect(button, &QPushButton::clicked, [this](){
        m_propertySetter();
    });
}

LocalPropertiesLabelConnector::LocalPropertiesLabelConnector(LocalPropertyString* fileName, LocalProperty<QByteArray>* imageSource, QLabel* label, const ImageConnectorParams& params)
    : Super([imageSource, label, fileName]{
        auto image = imageSource->Native();
        label->setProperty("a_image", image);
        auto suf = QFileInfo(*fileName).suffix();
        label->setPixmap(QPixmap::fromImage(QImage::fromData(*imageSource, suf.toLatin1()).scaled(label->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    }, [imageSource, label]{
        *imageSource = label->property("a_image").value<QByteArray>();
    }, label)
{
    if(params.BrowseButton != nullptr) {
        WidgetPushButtonWrapper w(params.BrowseButton);
        w.OnClicked().Connect(CDL, [this, fileName, label, params]{
            const auto& paths = WidgetsDialogsManager::GetInstance().AutomatedSourcePaths;
            QString path;
            if(paths.isEmpty()) {
                QFileDialog fileDialog(WidgetsDialogsManager::GetInstance().GetParentWindow(), "Select Image");
                if(!params.ForceDefaultDir.isEmpty()) {
                    fileDialog.setDirectory(params.ForceDefaultDir);
                }
                fileDialog.setFileMode(QFileDialog::ExistingFile);
                if(fileDialog.exec() != QDialog::Accepted) return;

                auto selectedUrls = fileDialog.selectedUrls();
                path = selectedUrls.first().toLocalFile();
            } else {
                path = paths.first();
            }
            *fileName = path;
            QFile file(path);

            if (!file.open(QFile::ReadOnly)){
                qCWarning(LC_CONSOLE) << tr("Can't load image ") << path << " " << file.errorString();
                return;
            }
            label->setProperty("a_image", ImageWrapper::CompressIfGreater(file.readAll(), params.MaxImageSize));
            m_propertySetter();
        }).MakeSafe(m_dispatcherConnections);
    }

    SharedPointer<EventFilterObject> ef(WidgetWrapper(label).AddEventFilter([this](QObject*, QEvent* event) -> bool {
        if(event->type() == QEvent::Resize) {
            m_widgetSetter();
        }
        return false;
    }));

    imageSource->OnChanged.Connect(CDL, [this, ef]{
        m_widgetSetter();
    }).MakeSafe(m_dispatcherConnections);

    if(params.ClearButton != nullptr) {
        WidgetPushButtonWrapper w(params.ClearButton);
        w.OnClicked().Connect(CDL, [this, label]{
            label->setProperty("a_image", QImage());
            m_propertySetter();
        }).MakeSafe(m_dispatcherConnections);
    }
}

LocalPropertiesLabelConnector::LocalPropertiesLabelConnector(LocalPropertyString* property, ElidedLabel* label)
    : Super([label, property]{
        label->setText(*property);
    }, []{})
{
    property->GetDispatcher().Connect(CONNECTION_DEBUG_LOCATION, [this]{
        m_widgetSetter();
    }).MakeSafe(m_dispatcherConnections);
}

LocalPropertiesLabelConnector::LocalPropertiesLabelConnector(LocalPropertyString* property, class QLabel* label)
    : Super([label, property]{
        label->setText(*property);
    }, []{})
{
    property->GetDispatcher().Connect(CONNECTION_DEBUG_LOCATION, [this]{
        m_widgetSetter();
    }).MakeSafe(m_dispatcherConnections);
}

LocalPropertiesTextEditConnector::LocalPropertiesTextEditConnector(LocalProperty<QString>* property, WidgetsTextEditLayout* textEdit, SubmitType submitType)
    : LocalPropertiesTextEditConnector(property, textEdit->textEdit(), submitType)
{

}

LocalPropertiesTextEditConnector::LocalPropertiesTextEditConnector(LocalProperty<QString>* property, QTextEdit* textEdit, LocalPropertiesTextEditConnector::SubmitType submitType)
    : Super([textEdit, property](){
    if(textEdit->toPlainText() != *property){
        textEdit->setText(*property);
    }
}, [textEdit, property]{
    *property = textEdit->toPlainText();
}, textEdit), m_textChanged(250)
{
    property->GetDispatcher().Connect(CONNECTION_DEBUG_LOCATION, [this]{
        m_widgetSetter();
    }).MakeSafe(m_dispatcherConnections);

    switch (submitType) {
    case SubmitType_OnEveryChange:
        m_connections.connect(textEdit, &QTextEdit::textChanged, [this](){
            if(!m_ignoreWidgetChange){
                m_textChanged.Call(CONNECTION_DEBUG_LOCATION, [this]{ m_propertySetter();});
            }
        });
        {
            // Commit right away on focus out: the delayed write can be lost if the editor is rebound or rebuilt within the delay
            auto alive = ::make_shared<bool>(true);
            QPointer<EventFilterObject> focusFilter(WidgetWrapper(textEdit).AddEventFilter([this, alive](QObject*, QEvent* event) {
                if(*alive && event->type() == QEvent::FocusOut && !m_ignoreWidgetChange) {
                    m_propertySetter();
                }
                return false;
            }));
            std::shared_ptr<void> filterGuard(nullptr, [alive, focusFilter](void*){
                *alive = false;
                if(focusFilter != nullptr) {
                    focusFilter->deleteLater();
                }
            });
            property->GetDispatcher().Connect(CONNECTION_DEBUG_LOCATION, [filterGuard]{}).MakeSafe(m_dispatcherConnections);
        }
        break;
    default:
        break;
    }
}

QVector<QAbstractButton*> convertPushButton(const QVector<QPushButton*>& buttons){
    QVector<QAbstractButton*> res; res.reserve(buttons.size());
    for(const auto& b : buttons){
        res.append(b);
    }
    return res;
}

LocalPropertiesPushButtonConnector::LocalPropertiesPushButtonConnector(LocalPropertyInt* property, const QVector<QPushButton*>& buttons)
    : LocalPropertiesPushButtonConnector(property, convertPushButton(buttons))
{

}

LocalPropertiesPushButtonConnector::LocalPropertiesPushButtonConnector(LocalPropertyInt* property, const QVector<QAbstractButton*>& buttons)
    : Super([buttons, property]{
                for(auto* button : buttons) {
                    WidgetAbstractButtonWrapper wrapper (button);
                    auto& checked = wrapper.WidgetChecked();
                    checked = false;
                    if(wrapper.GetWidget()->isChecked() != checked) { // Qt internally changed value
                        checked.Invoke();
                    }
                }
                if(*property >= 0 && *property < buttons.size()) {
                    WidgetAbstractButtonWrapper(buttons.at(*property)).WidgetChecked() = true;
                }
            }, [this, property]{
                *property = m_currentIndex;
            })
    , m_currentIndex(*property)
{

    property->GetDispatcher().Connect(CONNECTION_DEBUG_LOCATION, m_widgetSetter).MakeSafe(m_dispatcherConnections);

    qint32 i(0);
    for(auto* button : buttons) {
        button->setCheckable(true);
        WidgetAbstractButtonWrapper wrapper (button);
        wrapper.OnClicked().Connect(CONNECTION_DEBUG_LOCATION, [i, this]{
            ThreadsBase::DoMain(CONNECTION_DEBUG_LOCATION,[i, this]{
                m_currentIndex = i;
                m_propertySetter();
                m_widgetSetter();
            });
        }).MakeSafe(m_dispatcherConnections);
        wrapper.WidgetChecked() = false;
        ++i;
    }
    if(*property >= 0 && *property < buttons.size()) {
        WidgetAbstractButtonWrapper(buttons.at(*property)).WidgetChecked() = true;
    }

    ForceDisabled.Connect(CDL, [buttons](bool forceDisabled) {
        for(auto* w : buttons) {
            WidgetWrapper(w).ApplyStyleProperty(WidgetProperties::ForceDisabled, forceDisabled);
        }
    }).MakeSafe(m_dispatcherConnections);
}

LocalPropertiesPushButtonConnector::LocalPropertiesPushButtonConnector(LocalPropertyColor* property, WidgetsColorPicker* button)
    : Super([button, property]{
        button->Color = property->Native();
    }, [property, button]{
        *property = button->Color.Native();
    }, button)
{
    property->OnChanged.Connect(CONNECTION_DEBUG_LOCATION, [this]{
        m_widgetSetter();
    }).MakeSafe(m_dispatcherConnections);

    button->Color.OnChanged.Connect(CONNECTION_DEBUG_LOCATION, [this]{
        m_propertySetter();
    }).MakeSafe(m_dispatcherConnections);
}

LocalPropertiesDoubleSpinBoxConnector::LocalPropertiesDoubleSpinBoxConnector(LocalPropertyDoubleOptional* property, const LocalPropertiesDoubleSpinBoxConnectorExtractor& spinBox)
    : LocalPropertiesDoubleSpinBoxConnector(&property->Value, spinBox.SpinBox, [property](double value){
        property->Value = value;
    })
{
    spinBox.SpinBox->MakeOptional(&property->IsValid).MakeSafe(m_dispatcherConnections);
}

LocalPropertiesSpinBoxConnector::LocalPropertiesSpinBoxConnector(LocalPropertyInt* property, const LocalPropertiesSpinBoxConnectorExtractor& spinBox)
    : Super([spinBox, property](){
                if(spinBox->minimum() != property->GetMin() || spinBox->maximum() != property->GetMax()) {
                    spinBox->setRange(property->GetMin(), property->GetMax());
                }
                if(spinBox->value() != *property) {
                    spinBox->setValue(*property);
                }
            },
            [spinBox, property](){
                *property = spinBox->value();
            }, spinBox.SpinBox
    )
{
    property->GetDispatcher().Connect(CONNECTION_DEBUG_LOCATION, [this]{
        m_widgetSetter();
    }).MakeSafe(m_dispatcherConnections);
    property->OnMinMaxChanged.ConnectAndCall(CONNECTION_DEBUG_LOCATION, [spinBox, property]{
        QSignalBlocker blocker(spinBox.SpinBox);
        spinBox->setRange(property->GetMin(), property->GetMax());
    }).MakeSafe(m_dispatcherConnections);

    m_connections.connect(spinBox.SpinBox, QOverload<qint32>::of(&QSpinBox::valueChanged), [this](){
        m_propertySetter();
    });
}
LocalPropertiesSpinBoxConnector::LocalPropertiesSpinBoxConnector(LocalPropertyIntOptional* property, const LocalPropertiesSpinBoxConnectorExtractor& spinBox)
    : LocalPropertiesSpinBoxConnector(&property->Value, spinBox.SpinBox)
{
    spinBox.SpinBox->MakeOptional(&property->IsValid).MakeSafe(m_dispatcherConnections);
}

LocalPropertiesDoubleSpinBoxConnector::LocalPropertiesDoubleSpinBoxConnector(LocalPropertyDoubleDisplay* property, const LocalPropertiesDoubleSpinBoxConnectorExtractor& spinBox)
    : LocalPropertiesDoubleSpinBoxConnector(property, spinBox.SpinBox, [](double){})
{
    property->Precision.OnChanged.Connect(CONNECTION_DEBUG_LOCATION, [spinBox, property]{
        spinBox.SpinBox->setDecimals(property->Precision);
    }).MakeSafe(m_dispatcherConnections);
}

LocalPropertiesDoubleSpinBoxConnector::LocalPropertiesDoubleSpinBoxConnector(LocalPropertyDouble* property, const LocalPropertiesDoubleSpinBoxConnectorExtractor& spinBox, const std::function<void (double)>& propertySetter)
    : Super([spinBox, property](){
                auto precision = epsilon(spinBox->decimals() + 1);
                if(qIsNaN(*property)) {
                    return;
                }
                if(!fuzzyCompare(spinBox->minimum(), property->GetMin(), precision) || !fuzzyCompare(spinBox->maximum(), property->GetMax(), precision)) {
                    spinBox->setRange(property->GetMin(), property->GetMax());
                }
                if(!fuzzyCompare(spinBox->value(), *property, precision)) {
                    spinBox->setValue(*property);
                }
            },
            [spinBox, property, propertySetter](){
                if(propertySetter != nullptr) {
                    propertySetter(spinBox->value());
                    return;
                }
                property->SetValue(spinBox->value());
            }, spinBox.SpinBox
    )
{
    property->GetDispatcher().Connect(CONNECTION_DEBUG_LOCATION, [this]{
        m_widgetSetter();
    }).MakeSafe(m_dispatcherConnections);
    property->OnMinMaxChanged.ConnectAndCall(CONNECTION_DEBUG_LOCATION, [spinBox, property]{
        QSignalBlocker blocker(spinBox.SpinBox);
        spinBox->setRange(property->GetMin(), property->GetMax());
    }).MakeSafe(m_dispatcherConnections);

    m_connections.connect(spinBox.SpinBox, QOverload<double>::of(&QDoubleSpinBox::valueChanged), [this](){
        m_propertySetter();
    });
}

LocalPropertiesDoubleSpinBoxConnector::LocalPropertiesDoubleSpinBoxConnector(LocalPropertyFloat* property, const LocalPropertiesDoubleSpinBoxConnectorExtractor& spinBox)
    : Super([spinBox, property](){
                float precision = epsilon(spinBox->decimals());
                if(qIsNaN(*property)) {
                    return;
                }
                if(!fuzzyCompare((float)spinBox->minimum(), property->GetMin(), precision) || !fuzzyCompare((float)spinBox->maximum(), property->GetMax(), precision)) {
                    spinBox->setRange(property->GetMin(), property->GetMax());
                }
                if(!fuzzyCompare((float)spinBox->value(), *property, precision)) {
                    spinBox->setValue(*property);
                }
            },
            [spinBox, property](){
                  *property = spinBox->value();
            }, spinBox.SpinBox
    )
{
    property->GetDispatcher().Connect(CONNECTION_DEBUG_LOCATION, [this]{
        m_widgetSetter();
    }).MakeSafe(m_dispatcherConnections);
    property->OnMinMaxChanged.ConnectAndCall(CONNECTION_DEBUG_LOCATION, [spinBox, property]{
        QSignalBlocker blocker(spinBox.SpinBox);
        spinBox->setRange(property->GetMin(), property->GetMax());
    }).MakeSafe(m_dispatcherConnections);

    m_connections.connect(spinBox.SpinBox, QOverload<double>::of(&QDoubleSpinBox::valueChanged), [this](){
        m_propertySetter();
    });
}

void LocalPropertiesWidgetConnectorsContainer::Clear()
{
    auto old = ForceDisabled.Native();
    if(old) {
        ForceDisabled = false;
    }
    m_connectors.Clear();
    onClear();
    ForceDisabled = old;
}

LocalPropertiesComboBoxConnector::LocalPropertiesComboBoxConnector(LocalPropertyName* property, const LocalPropertiesComboBoxConnectorExtractor& combo)
    : LocalPropertiesComboBoxConnector(property, combo, IdRole)
{}

LocalPropertiesComboBoxConnector::LocalPropertiesComboBoxConnector(LocalPropertyInt* property, const LocalPropertiesComboBoxConnectorExtractor& combo)
    : LocalPropertiesComboBoxConnector(property, combo, [](const QModelIndex& index) { return index.row(); })
{}

void LocalPropertiesComboBoxConnector::connectComboBox(QComboBox* comboBox)
{
    m_connections.connect(comboBox, QOverload<qint32>::of(&QComboBox::activated), [this]{
        m_propertySetter();
    });

    m_connections.connect(comboBox->model(), &QAbstractItemModel::modelReset, [this]{
        m_widgetSetter();
    });
    m_connections.connect(comboBox->model(), &QAbstractItemModel::rowsInserted,       [this]{ m_widgetSetter(); });
    m_connections.connect(comboBox->model(), &QAbstractItemModel::rowsRemoved,        [this]{ m_widgetSetter(); });

    BlockInputWhenLocked(comboBox);
}

void LocalPropertiesComboBoxConnector::BlockInputWhenLocked(QComboBox* comboBox)
{
    // Vuetify readonly on a locked form: without this the list opened and highlighted items and the choice was then silently
    // reverted by m_propertySetter (UT-03)
    if(comboBox == nullptr || comboBox->property("w_lockInputBlocked").toBool()) {
        return;
    }
    comboBox->setProperty("w_lockInputBlocked", true);
    auto isLocked = [comboBox]{ return comboBox->property(WidgetProperties::ForceDisabled).toBool(); };
    auto updateLocked = [comboBox, isLocked]{
        if(isLocked()) {
            comboBox->hidePopup();
            comboBox->setCursor(Qt::ArrowCursor);
        } else {
            comboBox->unsetCursor();
        }
    };
    WidgetWrapper(comboBox).AddEventFilter([isLocked, updateLocked](QObject*, QEvent* e) {
        switch(e->type()) {
        case QEvent::DynamicPropertyChange:
            if(static_cast<QDynamicPropertyChangeEvent*>(e)->propertyName() == WidgetProperties::ForceDisabled) {
                updateLocked();
            }
            return false;
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonRelease:
        case QEvent::MouseButtonDblClick:
        case QEvent::Wheel:
            return isLocked();
        case QEvent::KeyPress: {
            if(!isLocked()) {
                return false;
            }
            // Only the keys that open the list or change the item; Return / Enter / Escape (the default button and closing of a
            // dialog), Tab and the shortcuts still pass (CR2-05)
            auto* keyEvent = static_cast<QKeyEvent*>(e);
            switch(keyEvent->key()) {
            case Qt::Key_Space:
            case Qt::Key_F4:
            case Qt::Key_Up:
            case Qt::Key_Down:
            case Qt::Key_PageUp:
            case Qt::Key_PageDown:
            case Qt::Key_Home:
            case Qt::Key_End:
                return true;
            default: {
                // keyboard search: a printable character picks an item
                const QString text = keyEvent->text();
                return !text.isEmpty() && text.at(0).isPrint() && !(keyEvent->modifiers() & (Qt::ControlModifier | Qt::AltModifier));
            }
            }
        }
        default:
            return false;
        }
    });
    // An editable combo box: its editor takes the keys, it may still move the caret and copy, not change the text
    if(auto* lineEdit = comboBox->lineEdit()) {
        WidgetWrapper(lineEdit).AddEventFilter([isLocked](QObject*, QEvent* e) {
            switch(e->type()) {
            case QEvent::ContextMenu:
                return isLocked();
            case QEvent::KeyPress: {
                if(!isLocked()) {
                    return false;
                }
                auto* keyEvent = static_cast<QKeyEvent*>(e);
                switch(keyEvent->key()) {
                case Qt::Key_Tab:
                case Qt::Key_Backtab:
                case Qt::Key_Return:
                case Qt::Key_Enter:
                case Qt::Key_Escape:
                case Qt::Key_Left:
                case Qt::Key_Right:
                case Qt::Key_Home:
                case Qt::Key_End:
                    return false;
                default:
                    return !keyEvent->matches(QKeySequence::Copy) && !keyEvent->matches(QKeySequence::SelectAll);
                }
            }
            default:
                return false;
            }
        });
    }
    if(isLocked()) {
        updateLocked(); // an unlocked combo box keeps whatever cursor it has
    }
}

void LocalPropertiesComboBoxConnector::setCurrentIndex(QComboBox* comboBox, const std::function<bool (const QModelIndex&)>& handler)
{
    comboBox->setCurrentIndex(ViewModelWrapper(comboBox->model()).IndexOf(handler, comboBox->modelColumn()));
}

void LocalPropertiesComboBoxConnector::showTextIfNotFound(QComboBox* combobox, const QString& text)
{
    if(combobox->currentIndex() == -1 && combobox->isEditable()) {
        combobox->setEditText(text);
    }
}

QModelIndex LocalPropertiesComboBoxConnector::currentIndex(QComboBox* combobox)
{
    if(combobox->currentIndex() == -1) {
        return QModelIndex();
    }
    return combobox->model()->index(combobox->currentIndex(), 0);
}

DispatcherConnections connectDateTime(const FAction& widgetSetter, const FAction& propertySetter, LocalPropertyDateTime* property, WidgetsDateTimeEdit* widgetDateTime, LocalPropertyDoubleOptional* timeShift)
{
    DispatcherConnections result;
    result += property->OnChanged.Connect(CDL, widgetSetter);
    result += widgetDateTime->CurrentDateTime.OnChanged.Connect(CDL, propertySetter);
    if(timeShift != nullptr) {
        result += widgetDateTime->TimeShift.ConnectFrom(CONNECTION_DEBUG_LOCATION, *timeShift);
    }
    return result;
}

LocalPropertiesDateTimeConnector::LocalPropertiesDateTimeConnector(LocalPropertyDate* property, const LocalPropertiesDateTimeConnectorExtractor& dateTime)
    : Super([dateTime, property](){
                dateTime->GetOrCreateDateProperty() = property->Native();
            },
            [dateTime, property](){
                *property = dateTime->GetOrCreateDateProperty().Native();
            }, dateTime.DateTime
    )
{
    property->OnChanged.Connect(CDL, [this]{
        m_widgetSetter();
    }).MakeSafe(m_dispatcherConnections);
    dateTime->GetOrCreateDateProperty().OnChanged.Connect(CDL, [this] {
        m_propertySetter();
    }).MakeSafe(m_dispatcherConnections);

    property->OnMinMaxChanged.ConnectAndCall(CONNECTION_DEBUG_LOCATION, [property, dateTime]{
        dateTime->GetOrCreateDateProperty().SetMinMax(property->GetMin(), property->GetMax());
    }).MakeSafe(m_dispatcherConnections);
}

LocalPropertiesDateTimeConnector::LocalPropertiesDateTimeConnector(LocalPropertyDateTime* property, const LocalPropertiesDateTimeConnectorExtractor& dateTime, LocalPropertyDoubleOptional* timeShift)
    : Super([dateTime, property](){
                dateTime->CurrentDateTime = property->Native();
            },
            [dateTime, property](){
                *property = dateTime->CurrentDateTime.Native();
            }, dateTime.DateTime
    )
{
    connectDateTime(m_widgetSetter, m_propertySetter, property, dateTime.DateTime, timeShift).MakeSafe(m_dispatcherConnections);

    property->OnMinMaxChanged.ConnectAndCall(CONNECTION_DEBUG_LOCATION, [property, dateTime]{
        dateTime->CurrentDateTime.SetMinMax(property->GetMin(), property->GetMax());
    }).MakeSafe(m_dispatcherConnections);
}

LocalPropertiesComboBoxConnectorExtractor::LocalPropertiesComboBoxConnectorExtractor(WidgetsComboBoxLayout* l)
    : ComboBox(l->comboBox())
{}

LocalPropertiesComboBoxConnectorExtractor::LocalPropertiesComboBoxConnectorExtractor(QComboBox* c)
    : ComboBox(c)
{}

LocalPropertiesSpinBoxConnectorExtractor::LocalPropertiesSpinBoxConnectorExtractor(WidgetsSpinBoxLayout* l)
    : LocalPropertiesSpinBoxConnectorExtractor(l->spinBox())
{

}

LocalPropertiesSpinBoxConnectorExtractor::LocalPropertiesSpinBoxConnectorExtractor(WidgetsSpinBoxWithCustomDisplay* s)
    : SpinBox(s)
{

}

LocalPropertiesDoubleSpinBoxConnectorExtractor::LocalPropertiesDoubleSpinBoxConnectorExtractor(WidgetsDoubleSpinBoxLayout* l)
    : LocalPropertiesDoubleSpinBoxConnectorExtractor(l->spinBox())
{

}

LocalPropertiesDoubleSpinBoxConnectorExtractor::LocalPropertiesDoubleSpinBoxConnectorExtractor(WidgetsDoubleSpinBoxWithCustomDisplay* s)
    : SpinBox(s)
{

}

LocalPropertiesDateTimeConnectorExtractor::LocalPropertiesDateTimeConnectorExtractor(WidgetsDateTimeEdit* l)
    : DateTime(l)
{

}

LocalPropertiesDateTimeConnectorExtractor::LocalPropertiesDateTimeConnectorExtractor(WidgetsDateTimeLayout* s)
    : LocalPropertiesDateTimeConnectorExtractor(s->dateTime()->GetLineEdit())
{

}
