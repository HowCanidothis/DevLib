#ifndef WIDGETS_DELEGATES_H
#define WIDGETS_DELEGATES_H

#include <QStyledItemDelegate>

#include <SharedModule/internal.hpp>

namespace Delegates {
    void AdjustDialogEditorToCell(QWidget* editor, const QStyleOptionViewItem& option);
}

class QStyledItemDelegateBase : public QStyledItemDelegate
{
    Q_OBJECT
    using Super = QStyledItemDelegate;
public:
    QStyledItemDelegateBase(QObject* parent);

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    QStyledItemDelegateBase* SetDrawRichText(bool draw) { m_drawRichText = draw; return this; }

protected:
    void initStyleOption(QStyleOptionViewItem *option,
                                const QModelIndex &index) const override;

    virtual qint32 rightPadding() const { return 0; }
    // An editor of the view of option is open on index (the item is painted without its text and icon).
    static bool IsEditorShown(const QStyleOptionViewItem& option, const QModelIndex& index);

private:
    bool m_drawRichText;
};

class QComboBox;
class DelegatesCombobox : public QStyledItemDelegateBase
{
    Q_OBJECT
    using Super = QStyledItemDelegateBase;
public:
    DelegatesCombobox (QObject* parent);
    DelegatesCombobox (const std::function<QStringList ()>& valuesExtractor, QObject* parent);

    DelegatesCombobox* SetInitializeHandler(const std::function<bool(QComboBox*, const QModelIndex& )>& handler) { m_initializeHandler = handler; return this; }
    DelegatesCombobox* SetAlignment(Qt::AlignmentFlag alignment) { m_aligment = alignment; return this; }

    QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    void setEditorData(QWidget* editor, const QModelIndex& index) const override;
    void setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const override;
    void updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;

    CommonDispatcher<QComboBox*, const QModelIndex&> OnEditorAboutToBeShown;
    CommonDispatcher<QComboBox*, const QModelIndex&> OnAboutToSetModelData;

protected:
    qint32 rightPadding() const override;

protected:
    std::function<QStringList ()> m_valuesExtractor;
    Qt::AlignmentFlag m_aligment;
    std::function<bool(QComboBox*, const QModelIndex& )> m_initializeHandler;
};

class DelegatesComboboxCustomViewModel : public DelegatesCombobox
{
    using Super = DelegatesCombobox;
public:
    using ModelGetter = std::function<QAbstractItemModel* ()>;
    DelegatesComboboxCustomViewModel(const ModelGetter& getter, QObject* parent, bool completer = true);
    QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem& option, const QModelIndex&) const override;

    DelegatesComboboxCustomViewModel* SetModelColumn(int c);
protected:
    int m_column;
    bool m_includeCompleter;
    ModelGetter m_getter;
};

class DelegatesIntSpinBox : public QStyledItemDelegateBase
{
    Q_OBJECT
    using Super = QStyledItemDelegateBase;
public:
    DelegatesIntSpinBox (QObject* parent);
    
    QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    void setEditorData(QWidget* editor, const QModelIndex& index) const override;
    void setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const override;
    void updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    bool editorEvent(QEvent* event, QAbstractItemModel* model, const QStyleOptionViewItem& option, const QModelIndex& index) override;
    
    void SetEditHandler(const std::function<bool(QAbstractItemModel*, const QModelIndex&)>& handler);
    
    CommonDispatcher<class QSpinBox*, const QModelIndex&> OnEditorAboutToBeShown;
    CommonDispatcher<int, const QModelIndex&> OnEditorValueChanged;
    CommonDispatcher<int, const QModelIndex&, bool&> OnEditingFinished;
    
private:    
    std::function<bool(QAbstractItemModel*, const QModelIndex&)> m_editHandler;
};

class DelegatesDoubleSpinBox : public QStyledItemDelegateBase
{
    Q_OBJECT
    using Super = QStyledItemDelegateBase;
public:
    DelegatesDoubleSpinBox (QObject* parent);

    QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    void setEditorData(QWidget* editor, const QModelIndex& index) const override;
    void setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const override;
    void updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    bool editorEvent(QEvent* event, QAbstractItemModel* model, const QStyleOptionViewItem& option, const QModelIndex& index) override;

    void SetEditHandler(const std::function<bool(QAbstractItemModel*, const QModelIndex&)>& handler);
    
    CommonDispatcher<class QDoubleSpinBox*, const QModelIndex&> OnEditorAboutToBeShown;
    CommonDispatcher<double, const QModelIndex&> OnEditorValueChanged;
    CommonDispatcher<double, const QModelIndex&, bool&> OnEditingFinished;
    
protected:
    std::function<bool(QAbstractItemModel*, const QModelIndex&)> m_editHandler;
};

class DelegatesColor : public QStyledItemDelegateBase
{
    Q_OBJECT
    using Super = QStyledItemDelegateBase;
public:
    DelegatesColor(QObject* parent)
        : Super(parent)
        , m_addResetColor(false)
        , m_alphaEnabled(true)
    {}

    QString displayText(const QVariant& value, const QLocale& locale) const override;
    QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    void setEditorData(QWidget* editor, const QModelIndex& index) const override;
    void setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const override;
    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    void updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    DelegatesColor* RemoveAlpha(){ m_alphaEnabled = false; return this;}
    DelegatesColor* AddResetColor() { m_addResetColor = true; return this; }

    CommonDispatcher<class QWidget*, const QModelIndex&> OnEditorAboutToBeShown;
    CommonDispatcher<QDateTime, const QModelIndex&> OnEditorValueChanged;

private:
    bool m_addResetColor;
    bool m_alphaEnabled;
    mutable class WidgetsDialog* m_editor;
};

class DelegatesLineEdit : public QStyledItemDelegateBase
{
    Q_OBJECT
    using Super = QStyledItemDelegateBase;
public:
    DelegatesLineEdit(QObject* parent);

    QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem& option, const QModelIndex& index) const override;

    CommonDispatcher<class QWidget*, const QModelIndex&> OnEditorAboutToBeShown;
};

class DelegatesDateTime : public QStyledItemDelegateBase
{
    Q_OBJECT
    using Super = QStyledItemDelegateBase;
public:
    DelegatesDateTime (QObject* parent);

	QString displayText(const QVariant& value, const QLocale& locale) const override;
    QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    void setEditorData(QWidget* editor, const QModelIndex& index) const override;
    void setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const override;
    void updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
	
	CommonDispatcher<class QWidget*, const QModelIndex&> OnEditorAboutToBeShown;
	CommonDispatcher<QDateTime, const QModelIndex&> OnEditorValueChanged;
    CommonDispatcher<QVariant&, const QModelIndex&> OnAboutToSetData;
};

class DelegatesDate : public DelegatesDateTime
{
    using Super = DelegatesDateTime;
public:
    DelegatesDate(QObject* parent)
        : Super(parent)
    {}
    QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    void setEditorData(QWidget* editor, const QModelIndex& index) const override;
    void setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const override;
    void updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option, const QModelIndex& index) const override;

private:
    mutable LocalPropertyDateTime m_dateTime;
    mutable class WidgetsDateTimeWidget* m_editor;
    mutable bool m_accepted;
};

class DelegatesCheckBox : public QStyledItemDelegateBase
{
    Q_OBJECT
    using Super = QStyledItemDelegateBase;
public:
    DelegatesCheckBox (QObject* parent);

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    bool editorEvent(QEvent* event, QAbstractItemModel* model, const QStyleOptionViewItem& option, const QModelIndex& index) override;
    QString displayText(const QVariant& value, const QLocale& locale) const override;
};

class DelegatesDateTimePicker : public DelegatesDateTime
{
    using Super = DelegatesDateTime;
public:
    DelegatesDateTimePicker(QObject* parent);

    QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    void updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option, const QModelIndex&) const override;
    void setEditorData(QWidget* , const QModelIndex& ) const override {}
    void setModelData(QWidget* , QAbstractItemModel* model, const QModelIndex& index) const override;

    static void AttachDateTimeRange(DelegatesDateTimePicker* delegate, const QPair<int, int>& columns, LocalPropertyDateTime* start = nullptr, LocalPropertyDateTime* stop = nullptr);

private:
    mutable bool m_accepted;
};

class DelegatesTimePicker : public DelegatesDateTime
{
    using Super = DelegatesDateTime;
public:
    DelegatesTimePicker(QObject* parent)
        : Super(parent)
    {}

    QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    void updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option, const QModelIndex&) const override;
    void setEditorData(QWidget* , const QModelIndex& ) const override {}
    void setModelData(QWidget* , QAbstractItemModel* model, const QModelIndex& index) const override;

private:
    mutable class WidgetsTimeWidget* m_editor;
};

class WidgetsMonthPopupPicker;
class DelegatesMonth : public DelegatesDateTime
{
    using Super = DelegatesDateTime;
public:
    DelegatesMonth(QObject* parent)
        : Super(parent)
    {}
    using DisplayHandler = std::function<QString(const QVariant&, const QLocale&)>;
    void SetDiplayText(const DisplayHandler& displayHandler);
    QString displayText(const QVariant& value, const QLocale& locale) const override;
    QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem& option, const QModelIndex& index) const override;
    void updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option, const QModelIndex&) const override;
    void setEditorData(QWidget* w, const QModelIndex& ) const override;
    void setModelData(QWidget* , QAbstractItemModel* model, const QModelIndex& index) const override;
private:
    DisplayHandler m_displayHandler;
    mutable bool m_apply;
    mutable class WidgetsMonthPicker* m_editor;
};

#endif // DELEGATES_H
