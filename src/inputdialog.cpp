#include "inputdialog.h"

#include <QDialog>
#include <functional>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QSpinBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QPushButton>
#include <QApplication>

namespace {

int runInputDialog(const QString &title, const QString &label,
                   QWidget *input, QWidget *parent,
                   std::function<void()> onAccepted = nullptr)
{
    QDialog dlg(parent);
    dlg.setWindowTitle(title);
    dlg.setMinimumSize(420, 180);
    dlg.setWindowFlags(dlg.windowFlags() & ~Qt::WindowContextHelpButtonHint);
    dlg.setWindowModality(Qt::WindowModal);

    auto *titleLabel = new QLabel(title);
    QFont f = titleLabel->font();
    f.setBold(true);
    f.setPointSize(f.pointSize() + 1);
    titleLabel->setFont(f);

    auto *labelLabel = new QLabel(label);
    labelLabel->setWordWrap(true);

    auto *buttonBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttonBox->button(QDialogButtonBox::Ok)->setDefault(true);

    auto *mainLayout = new QVBoxLayout(&dlg);
    mainLayout->setSpacing(12);
    mainLayout->addWidget(titleLabel);
    mainLayout->addWidget(labelLabel);
    mainLayout->addWidget(input);
    mainLayout->addWidget(buttonBox);

    QObject::connect(buttonBox, &QDialogButtonBox::accepted, [&]() {
        if (onAccepted) onAccepted();
        dlg.accept();
    });
    QObject::connect(buttonBox, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    return dlg.exec();
}

} // namespace

QString InputDialog::getText(const QString &title, const QString &label,
                             const QString &text, bool *ok,
                             QWidget *parent, QLineEdit::EchoMode echo)
{
    QLineEdit *edit = new QLineEdit(text);
    edit->setEchoMode(echo);
    if (echo == QLineEdit::Normal)
        edit->selectAll();

    QString result;
    int res = runInputDialog(title, label, edit, parent, [&]() {
        result = edit->text();
    });
    if (ok)
        *ok = (res == QDialog::Accepted);
    return (res == QDialog::Accepted) ? result : QString();
}

int InputDialog::getInt(const QString &title, const QString &label,
                        int value, int min, int max, int step,
                        bool *ok, QWidget *parent)
{
    QSpinBox *spin = new QSpinBox;
    spin->setRange(min, max);
    spin->setValue(value);
    spin->setSingleStep(step);
    spin->setAlignment(Qt::AlignLeft);
    spin->selectAll();

    int result = 0;
    int res = runInputDialog(title, label, spin, parent, [&]() {
        result = spin->value();
    });
    if (ok)
        *ok = (res == QDialog::Accepted);
    return (res == QDialog::Accepted) ? result : 0;
}

QString InputDialog::getItem(const QString &title, const QString &label,
                             const QStringList &items, int current, bool editable,
                             bool *ok, QWidget *parent)
{
    QComboBox *combo = new QComboBox;
    combo->addItems(items);
    combo->setCurrentIndex(qMax(0, current));
    combo->setEditable(editable);
    combo->setMinimumWidth(300);

    QString result;
    int res = runInputDialog(title, label, combo, parent, [&]() {
        result = combo->currentText();
    });
    if (ok)
        *ok = (res == QDialog::Accepted);
    return (res == QDialog::Accepted) ? result : QString();
}
