#ifndef QUICKVIEWWIDGET_H
#define QUICKVIEWWIDGET_H

#include <QWidget>
#include <QStackedWidget>
#include <QString>

class LargeFileViewer;
class QLabel;
class QTextEdit;

/**
 * @brief F3-style quick view of a single file: text (virtualized, any size),
 *        image, binary hex, or rendered Markdown — chosen automatically.
 *        Esc (or F3 again) emits closeRequested().
 */
class QuickViewWidget : public QWidget
{
    Q_OBJECT

public:
    enum Mode { Empty, Text, Hex, Image, Markdown };

    explicit QuickViewWidget(const QString &filePath, QWidget *parent = nullptr);

    Mode mode() const { return m_mode; }
    QString filePath() const { return m_filePath; }

signals:
    void closeRequested();

protected:
    void keyPressEvent(QKeyEvent *event) override;

private:
    void buildView();

    QString m_filePath;
    Mode m_mode = Empty;
    QStackedWidget *m_stack = nullptr;
    LargeFileViewer *m_viewer = nullptr;
    QLabel *m_imageLabel = nullptr;
    QTextEdit *m_mdView = nullptr;
};

#endif // QUICKVIEWWIDGET_H
