#include "progressdialog.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QTimer>
#include <QCloseEvent>
#include <QKeyEvent>
#include <QApplication>
#include <QStyle>

ProgressDialog::ProgressDialog(const QString &labelText,
                               const QString &cancelButtonText,
                               int minimum, int maximum,
                               QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(tr("Progress"));
    setMinimumSize(440, 160);
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);
    setWindowModality(Qt::WindowModal);

    m_label = new QLabel(labelText);
    m_label->setTextFormat(Qt::PlainText);
    m_label->setWordWrap(true);

    m_bar = new QProgressBar;
    m_bar->setRange(minimum, maximum);
    m_bar->setValue(minimum);
    m_min = minimum;
    m_max = maximum;

    m_cancelBtn = new QPushButton(cancelButtonText);
    connect(m_cancelBtn, &QPushButton::clicked, this, [this]() {
        m_canceled = true;
        emit canceled();
    });

    auto *btnLayout = new QHBoxLayout;
    btnLayout->addStretch();
    btnLayout->addWidget(m_cancelBtn);

    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(12);
    mainLayout->addWidget(m_label);
    mainLayout->addWidget(m_bar);
    mainLayout->addLayout(btnLayout);

    m_showTimer = new QTimer(this);
    m_showTimer->setSingleShot(true);
    connect(m_showTimer, &QTimer::timeout, this, &ProgressDialog::ensureVisible);

    if (m_minDuration > 0) {
        hide();
        m_showTimer->start(m_minDuration);
    } else {
        m_shown = true;
    }
}

void ProgressDialog::setLabelText(const QString &text)
{
    m_label->setText(text);
}

void ProgressDialog::setRange(int minimum, int maximum)
{
    m_min = minimum;
    m_max = maximum;
    m_bar->setRange(minimum, maximum);
}

void ProgressDialog::setValue(int value)
{
    if (m_canceled)
        return;

    m_bar->setValue(value);

    if (!m_shown)
        ensureVisible(); // reveal as soon as real progress starts

    if (m_autoClose && value >= m_max && m_max > m_min) {
        ensureVisible();
        accept();
    }
}

int ProgressDialog::value() const
{
    return m_bar->value();
}

void ProgressDialog::setCancelButtonText(const QString &text)
{
    m_cancelBtn->setText(text);
}

bool ProgressDialog::wasCanceled() const
{
    return m_canceled;
}

void ProgressDialog::setMinimumDuration(int ms)
{
    m_minDuration = ms;
    if (ms > 0 && !m_shown) {
        hide();
        m_showTimer->start(ms);
    }
}

void ProgressDialog::setAutoClose(bool enabled)
{
    m_autoClose = enabled;
}

void ProgressDialog::setAutoReset(bool enabled)
{
    m_autoReset = enabled;
}

void ProgressDialog::closeEvent(QCloseEvent *event)
{
    m_canceled = true;
    emit canceled();
    event->accept();
}

void ProgressDialog::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        m_canceled = true;
        emit canceled();
        accept();
        return;
    }
    QDialog::keyPressEvent(event);
}

void ProgressDialog::ensureVisible()
{
    if (m_shown)
        return;
    m_shown = true;
    if (m_showTimer->isActive())
        m_showTimer->stop();
    show();
    raise();
    activateWindow();
}

void ProgressDialog::reset()
{
    m_bar->reset();
    m_canceled = false;
}
