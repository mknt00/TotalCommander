#ifndef TERMINALWIDGET_H
#define TERMINALWIDGET_H

#include <QWidget>

class QTermWidget;

class TerminalWidget : public QWidget
{
    Q_OBJECT

public:
    explicit TerminalWidget(QWidget *parent = nullptr);
    ~TerminalWidget();
    void setWorkingDirectory(const QString &dir);

signals:
    void openPath(const QString &path);

private:
    QTermWidget *m_term;
};

#endif // TERMINALWIDGET_H
