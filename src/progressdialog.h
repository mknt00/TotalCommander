#pragma once

#include <QDialog>

class QLabel;
class QProgressBar;
class QPushButton;
class QTimer;

/**
 * @brief A themed, resizable replacement for QProgressDialog.
 *
 * Provides an API close to QProgressDialog so existing call sites can be
 * swapped with minimal changes. Inherits the global Fusion stylesheet.
 */
class ProgressDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ProgressDialog(const QString &labelText,
                            const QString &cancelButtonText,
                            int minimum, int maximum,
                            QWidget *parent = nullptr);

    void setLabelText(const QString &text);
    void setRange(int minimum, int maximum);
    void setValue(int value);
    int value() const;
    void setCancelButtonText(const QString &text);
    bool wasCanceled() const;
    void setMinimumDuration(int ms);
    void setAutoClose(bool enabled);
    void setAutoReset(bool enabled);

signals:
    void canceled();

protected:
    void closeEvent(QCloseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    void ensureVisible();
    void reset();

    QLabel *m_label;
    QProgressBar *m_bar;
    QPushButton *m_cancelBtn;
    QTimer *m_showTimer;

    bool m_canceled = false;
    bool m_autoClose = true;
    bool m_autoReset = true;
    bool m_shown = false;
    int m_minDuration = 0;
    int m_min = 0;
    int m_max = 0;
};
