#ifndef WIDGETSHEADERPATH_H
#define WIDGETSHEADERPATH_H

#include <QEvent>
#include <QLineEdit>

// The path of a form header ("Well / Job", WidgetsHeaderLayout): as wide as its text, and the first to give way in a narrow
// header - it is cut from the right (the tool tip has the whole of it) instead of lying under the name and the buttons.
// No Q_OBJECT: a QLineEdit for the style sheets.
class WidgetsHeaderPath : public QLineEdit
{
public:
    explicit WidgetsHeaderPath(QWidget* parent = nullptr)
        : QLineEdit(parent)
    {
        connect(this, &QLineEdit::textChanged, this, [this]{
            setCursorPosition(0); // the beginning is shown, not the end
            updateGeometry();
            updateToolTip();
        });
    }

    QSize sizeHint() const override
    {
        const QMargins margins = contentsMargins();
        return QSize(fontMetrics().horizontalAdvance(text()) + margins.left() + margins.right() + 22, QLineEdit::sizeHint().height());
    }
    QSize minimumSizeHint() const override
    {
        return QSize(0, QLineEdit::minimumSizeHint().height());
    }

protected:
    void resizeEvent(QResizeEvent* e) override
    {
        QLineEdit::resizeEvent(e);
        updateToolTip();
    }
    void changeEvent(QEvent* e) override
    {
        QLineEdit::changeEvent(e);
        if(e->type() == QEvent::StyleChange || e->type() == QEvent::FontChange) {
            updateGeometry();
        }
    }

private:
    void updateToolTip()
    {
        setToolTip(width() < sizeHint().width() ? text() : QString());
    }
};

#endif // WIDGETSHEADERPATH_H
