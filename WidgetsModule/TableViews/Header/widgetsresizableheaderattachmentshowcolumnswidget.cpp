#include "widgetsresizableheaderattachmentshowcolumnswidget.h"
#include "ui_widgetsresizableheaderattachmentshowcolumnswidget.h"

#include <QHeaderView>
#include <QMenu>
#include <QPushButton>

#ifdef UNITS_MODULE_LIB
#include <UnitsModule/internal.hpp>
#endif

#include "WidgetsModule/Models/modelstablebase.h"
#include "WidgetsModule/Models/modelsfiltermodelbase.h"
#include "WidgetsModule/Models/viewmodelsdefaultcomponents.h"
#include "WidgetsModule/Utils/widgethelpers.h"
#include "WidgetsModule/widgetsdeclarations.h"
#include "WidgetsModule/Managers/widgetsstandardtableheadermanager.h"
#include "WidgetsModule/TableViews/widgetstableviewbase.h"

struct WidgetsResizableHeaderAttachmentShowColumnsData
{
    QString Text;
    qint32 LogicalIndex;
};

DECLARE_MODEL_BY_TYPE(WidgetsResizableHeaderAttachmentShowColumnsData);

class WidgetsResizableHeaderAttachmentShowColumnsViewModel : public TViewModelsTableBase<WidgetsResizableHeaderAttachmentShowColumnsDataModel>
{
    using Super = TViewModelsTableBase<WidgetsResizableHeaderAttachmentShowColumnsDataModel>;
public:
    WidgetsResizableHeaderAttachmentShowColumnsViewModel(QHeaderView* hv)
        : Super(hv)
        , m_hv(hv)
    {}

    bool setData(const QModelIndex& mi, const QVariant& v, qint32 role) override
    {
        if(!mi.isValid() || GetData() == nullptr) {
            return false;
        }
        if(role == Qt::CheckStateRole) {
            const auto& at = GetData()->At(mi.row());
            m_hv->setSectionHidden(at.LogicalIndex, v.toInt() != Qt::Checked);
            WidgetsStandardTableHeaderManager::GetInstance().NotifyUserAction(m_hv); // a user action: saved (HeaderState v2)
            SectionChanged();
            m_hv->update();
            return true;
        }
        return false;
    }

    QVariant data(const QModelIndex& mi, qint32 role) const override
    {
        auto data = GetData();
        if(data == nullptr || !mi.isValid()) {
            return QVariant();
        }
        switch(role) {
        case Qt::CheckStateRole: {
            const auto& at = data->At(mi.row());
            return m_hv->isSectionHidden(at.LogicalIndex) ? Qt::Unchecked : Qt::Checked;
        }
        default: break;
        }
        return Super::data(mi, role);
    }

    Qt::ItemFlags flags(const QModelIndex& mi) const override
    {
        return Qt::ItemIsEnabled | Qt::ItemIsUserCheckable;
    }

    Dispatcher SectionChanged;

private:
    QHeaderView* m_hv;
};

struct WidgetsResizableHeaderAttachmentFilterData
{
    WidgetsResizableHeaderAttachmentFilterData()
        : IsShown(Qt::PartiallyChecked)
    {
        OnChanged.ConnectFrom(CDL, Text);
    }

    LocalPropertyString Text;
    LocalPropertyInt IsShown;

    bool HasFilter() const { return true; }

    Dispatcher OnChanged;
};

WidgetsResizableHeaderAttachmentShowColumnsWidget::WidgetsResizableHeaderAttachmentShowColumnsWidget(QWidget *parent)
    : QFrame(parent)
    , ui(new Ui::WidgetsResizableHeaderAttachmentShowColumnsWidget)
    , m_viewModel(nullptr)
    , m_proxy(nullptr)
{
    ui->setupUi(this);
    WidgetAbstractButtonWrapper(ui->checkBox).SetOnClicked([this]{
        if(ui->checkBox->checkState() == Qt::PartiallyChecked) {
            ui->checkBox->setChecked(true);
        }
    });
    // Cloud AgTable column menu: autoSizeThis / Reset Columns (AgTable.vue:970, 1002-1018). Autosize drops the user width of
    // the column the menu was opened on; Reset drops every user width and takes the order / visibility of the view back.
    // Menu-like actions: left-aligned text buttons (ButtonRole::IconWithText) right under the column list (UT4-08: centred
    // text below a large empty gap)
    m_autosizeButton = new QPushButton(tr("Autosize column"), this);
    m_resetButton = new QPushButton(tr("Reset columns"), this);
    m_autosizeButton->setToolTip(tr("Fit the column to its title and values and keep that width"));
    m_resetButton->setToolTip(tr("Forget the column widths, order and visibility you changed"));
    for(auto* button : { m_autosizeButton, m_resetButton }) {
        WidgetAbstractButtonWrapper(button).SetControl(ButtonRole::IconWithText);
        ui->verticalLayout->addWidget(button);
    }
    // The list is as high as its rows (up to 10), no empty area under a short list
    ui->listView->setSizeAdjustPolicy(QAbstractScrollArea::AdjustToContents);
    WidgetAbstractButtonWrapper(m_autosizeButton).SetOnClicked([this]{
        auto* table = m_header.isNull() ? nullptr : qobject_cast<WidgetsTableViewBase*>(m_header->parentWidget());
        if(table != nullptr && m_logicalIndex >= 0) {
            table->AutosizeColumn(m_logicalIndex);
        }
        closeMenu();
    });
    WidgetAbstractButtonWrapper(m_resetButton).SetOnClicked([this]{
        if(!m_header.isNull()) {
            WidgetsStandardTableHeaderManager::GetInstance().ResetColumns(m_header);
        }
        closeMenu();
    });
}

void WidgetsResizableHeaderAttachmentShowColumnsWidget::closeMenu()
{
    for(QWidget* parent = parentWidget(); parent != nullptr; parent = parent->parentWidget()) {
        if(auto* menu = qobject_cast<QMenu*>(parent)) {
            menu->close();
            return;
        }
    }
}

WidgetsResizableHeaderAttachmentShowColumnsWidget::~WidgetsResizableHeaderAttachmentShowColumnsWidget()
{
    delete ui;
}

void WidgetsResizableHeaderAttachmentShowColumnsWidget::SetHeaderView(QHeaderView* hv, const DescTableViewParams& params, qint32 logicalIndex)
{
    m_connectors.Clear();
    if(m_proxy != nullptr) {
        m_viewModel->deleteLater();
    }
    m_header = hv;
    m_logicalIndex = logicalIndex;

    if(hv == nullptr) {
        m_proxy = nullptr;
        m_viewModel = nullptr;
        return;
    }
    auto* table = qobject_cast<WidgetsTableViewBase*>(hv->parentWidget());
    const bool resettable = params.ColumnsResettable && hv->orientation() == Qt::Horizontal;
    m_resetButton->setVisible(resettable);
    m_autosizeButton->setVisible(resettable && table != nullptr && logicalIndex >= 0 && table->IsColumnResizable(logicalIndex));

    auto model = ::make_shared<WidgetsResizableHeaderAttachmentShowColumnsDataModel>();
    for(qint32 i(0); i < hv->count(); ++i) {
        auto foundIt = params.ColumnsParams.constFind(i);
        if(foundIt != params.ColumnsParams.cend()) {
            if(!foundIt->CanBeHidden) {
                continue;
            }
        }
        model->EditSilent().append({ hv->model()->headerData(i, hv->orientation()).toString(), i });
    }

    auto* viewModel = new WidgetsResizableHeaderAttachmentShowColumnsViewModel(hv);
    viewModel->Builder().AddString(0, TR_NONE, &WidgetsResizableHeaderAttachmentShowColumnsData::Text).AddDefaultColors();
    viewModel->SetData(model);
    m_viewModel = viewModel;
    auto* proxy = new ViewModelsFilterModelBase(hv);
    proxy->setSourceModel(m_viewModel);
    m_proxy = proxy;

    auto* filterComponent = new ViewModelsTableFilterComponent<WidgetsResizableHeaderAttachmentFilterData>(proxy, [this](const WidgetsResizableHeaderAttachmentFilterData& f, qint32 index){
        if(!f.Text.Native().isEmpty()) {
            if(!m_viewModel->index(index, 0).data().toString().contains(f.Text, Qt::CaseInsensitive)) {
                return false;
            }
        }
        return true;
    });
    viewModel->SectionChanged.ConnectAndCall(CDL, [model, hv, filterComponent]{
        auto count = 0;
        auto hiddenCount = 0;
        for(const auto& c : *model) {
            if(hv->isSectionHidden(c.LogicalIndex)) {
                ++hiddenCount;
            }
            ++count;
        }
        if(hiddenCount == count) {
            filterComponent->FilterData.IsShown = Qt::Unchecked;
        } else if(hiddenCount == 0) {
            filterComponent->FilterData.IsShown = Qt::Checked;
        } else {
            filterComponent->FilterData.IsShown = Qt::PartiallyChecked;
        }
    });
    filterComponent->FilterData.IsShown.Connect(CDL, [this, hv, model](qint32 state) {
        if(state == Qt::PartiallyChecked) {
            return;
        }
        for(const auto& c : *model) {
            hv->setSectionHidden(c.LogicalIndex, !state);
        }
        WidgetsStandardTableHeaderManager::GetInstance().NotifyUserAction(hv); // a user action: saved (HeaderState v2)
        ui->listView->update();
    });

    m_connectors.AddConnector<LocalPropertiesLineEditConnector>(&filterComponent->FilterData.Text, ui->lineEdit);
    m_connectors.AddConnector<LocalPropertiesCheckBoxConnector>(&filterComponent->FilterData.IsShown, ui->checkBox);
    ui->listView->setModel(proxy);
    {
        const qint32 rows = qBound(1, proxy->rowCount(), 10);
        qint32 rowHeight = ui->listView->sizeHintForRow(0);
        if(rowHeight <= 0) {
            rowHeight = ui->listView->fontMetrics().height() + 8;
        }
        ui->listView->setMaximumHeight(rows * rowHeight + 2 * ui->listView->frameWidth());
    }
}
