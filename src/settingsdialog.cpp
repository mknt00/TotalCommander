#include "settingsdialog.h"
#include "settingsmanager.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QColorDialog>
#include <QDialogButtonBox>
#include <QApplication>
#include <QStyle>

SettingsDialog::SettingsDialog(SettingsManager *settings, QWidget *parent)
    : QDialog(parent)
    , m_settings(settings)
{
    setWindowTitle(tr("Settings"));
    setMinimumSize(520, 450);

    m_tabWidget = new QTabWidget(this);

    setupFontsTab();
    setupColorsTab();
    setupGeneralTab();

    // Bottom buttons
    QDialogButtonBox *buttonBox = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel | QDialogButtonBox::Apply, this);

    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->addWidget(m_tabWidget);
    mainLayout->addWidget(buttonBox);
    setLayout(mainLayout);

    connect(buttonBox, &QDialogButtonBox::accepted, this, &SettingsDialog::onOkClicked);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttonBox->button(QDialogButtonBox::Apply), &QPushButton::clicked,
            this, &SettingsDialog::onApplyClicked);

    loadSettings();
}

void SettingsDialog::setupFontsTab()
{
    QWidget *tab = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(tab);

    // Menu font
    QGroupBox *menuGroup = new QGroupBox(tr("Menu"), tab);
    QFormLayout *menuForm = new QFormLayout(menuGroup);
    m_menuFontSize = new QSpinBox(menuGroup);
    m_menuFontSize->setRange(10, 36);
    m_menuFontSize->setSuffix(" px");
    m_menuFontBold = new QCheckBox(tr("Bold"), menuGroup);
    menuForm->addRow(tr("Font size:"), m_menuFontSize);
    menuForm->addRow(QString(), m_menuFontBold);
    layout->addWidget(menuGroup);

    // Toolbar font
    QGroupBox *toolbarGroup = new QGroupBox(tr("Toolbar"), tab);
    QFormLayout *toolbarForm = new QFormLayout(toolbarGroup);
    m_toolbarFontSize = new QSpinBox(toolbarGroup);
    m_toolbarFontSize->setRange(10, 36);
    m_toolbarFontSize->setSuffix(" px");
    m_toolbarFontBold = new QCheckBox(tr("Bold"), toolbarGroup);
    toolbarForm->addRow(tr("Font size:"), m_toolbarFontSize);
    toolbarForm->addRow(QString(), m_toolbarFontBold);
    layout->addWidget(toolbarGroup);

    // File list font
    QGroupBox *fileListGroup = new QGroupBox(tr("File List"), tab);
    QFormLayout *fileListForm = new QFormLayout(fileListGroup);
    m_fileListFontSize = new QSpinBox(fileListGroup);
    m_fileListFontSize->setRange(10, 36);
    m_fileListFontSize->setSuffix(" px");
    m_fileListFontBold = new QCheckBox(tr("Bold"), fileListGroup);
    fileListForm->addRow(tr("Font size:"), m_fileListFontSize);
    fileListForm->addRow(QString(), m_fileListFontBold);
    layout->addWidget(fileListGroup);

    layout->addStretch();
    m_tabWidget->addTab(tab, tr("Fonts"));
}

void SettingsDialog::setupColorsTab()
{
    QWidget *tab = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(tab);

    QLabel *info = new QLabel(tr("Click a color button to change the text color for each file type."), tab);
    info->setWordWrap(true);
    layout->addWidget(info);

    QFormLayout *form = new QFormLayout();

    QStringList keys = m_settings->getFileTypeKeys();
    for (const QString &key : keys) {
        QString displayName = m_settings->getFileTypeDisplayName(key);
        QPushButton *btn = new QPushButton(tab);
        btn->setFixedSize(60, 28);
        btn->setCursor(Qt::PointingHandCursor);

        ColorEntry entry;
        entry.typeKey = key;
        entry.button = btn;
        entry.color = m_settings->getFileTypeColor(key);
        m_colorEntries.append(entry);

        connect(btn, &QPushButton::clicked, this, &SettingsDialog::onColorButtonClicked);

        // Row: label + button + preview text
        QHBoxLayout *row = new QHBoxLayout();
        row->addWidget(btn);
        QLabel *sample = new QLabel(displayName, tab);
        sample->setStyleSheet(QString("color: %1; font-weight: bold;").arg(entry.color.name()));
        sample->setProperty("colorEntryIndex", m_colorEntries.size() - 1);
        row->addWidget(sample);
        row->addStretch();

        form->addRow(displayName + ":", row);
    }

    layout->addLayout(form);
    layout->addStretch();
    m_tabWidget->addTab(tab, tr("Colors"));
}

void SettingsDialog::setupGeneralTab()
{
    QWidget *tab = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(tab);

    // Language
    QGroupBox *langGroup = new QGroupBox(tr("Language"), tab);
    QVBoxLayout *langLayout = new QVBoxLayout(langGroup);
    m_languageCombo = new QComboBox(langGroup);
    m_languageCombo->addItem("English", "en");
    m_languageCombo->addItem("中文", "zh");
    langLayout->addWidget(m_languageCombo);
    layout->addWidget(langGroup);

    // Show hidden files
    QGroupBox *viewGroup = new QGroupBox(tr("View"), tab);
    QVBoxLayout *viewLayout = new QVBoxLayout(viewGroup);
    m_showHiddenCheck = new QCheckBox(tr("Show hidden files"), viewGroup);
    viewLayout->addWidget(m_showHiddenCheck);
    layout->addWidget(viewGroup);

    layout->addStretch();
    m_tabWidget->addTab(tab, tr("General"));
}

void SettingsDialog::loadSettings()
{
    // Fonts
    m_menuFontSize->setValue(m_settings->getMenuFontSize());
    m_menuFontBold->setChecked(m_settings->getMenuFontBold());
    m_toolbarFontSize->setValue(m_settings->getToolbarFontSize());
    m_toolbarFontBold->setChecked(m_settings->getToolbarFontBold());
    m_fileListFontSize->setValue(m_settings->getFileListFontSize());
    m_fileListFontBold->setChecked(m_settings->getFileListFontBold());

    // Colors
    for (int i = 0; i < m_colorEntries.size(); ++i) {
        QColor c = m_settings->getFileTypeColor(m_colorEntries[i].typeKey);
        m_colorEntries[i].color = c;
        m_colorEntries[i].button->setStyleSheet(
            QString("background-color: %1; border: 1px solid #999; border-radius: 3px;").arg(c.name()));

        // Update sample label in the same row
        QFormLayout *form = qobject_cast<QFormLayout*>(m_colorEntries[i].button->parentWidget()->layout());
        if (form) {
            // Find the sample label via property
            QList<QLabel*> labels = m_colorEntries[i].button->parentWidget()->findChildren<QLabel*>();
            for (QLabel *lbl : labels) {
                if (lbl->property("colorEntryIndex").toInt() == i) {
                    lbl->setStyleSheet(QString("color: %1; font-weight: bold;").arg(c.name()));
                    break;
                }
            }
        }
    }

    // General
    QString lang = m_settings->getCurrentLanguage();
    int idx = m_languageCombo->findData(lang);
    if (idx >= 0) m_languageCombo->setCurrentIndex(idx);
    m_showHiddenCheck->setChecked(m_settings->getShowHiddenFiles());
}

void SettingsDialog::applySettings()
{
    // Save fonts
    m_settings->setMenuFontSize(m_menuFontSize->value());
    m_settings->setMenuFontBold(m_menuFontBold->isChecked());
    m_settings->setToolbarFontSize(m_toolbarFontSize->value());
    m_settings->setToolbarFontBold(m_toolbarFontBold->isChecked());
    m_settings->setFileListFontSize(m_fileListFontSize->value());
    m_settings->setFileListFontBold(m_fileListFontBold->isChecked());

    // Save colors
    for (const ColorEntry &entry : m_colorEntries) {
        m_settings->setFileTypeColor(entry.typeKey, entry.color);
    }

    // Save general
    m_settings->setCurrentLanguage(m_languageCombo->currentData().toString());
    m_settings->setShowHiddenFiles(m_showHiddenCheck->isChecked());

    m_settings->saveSettings();

    emit settingsApplied();
}

void SettingsDialog::onOkClicked()
{
    applySettings();
    accept();
}

void SettingsDialog::onApplyClicked()
{
    applySettings();
}

void SettingsDialog::onColorButtonClicked()
{
    QPushButton *btn = qobject_cast<QPushButton*>(sender());
    if (!btn) return;

    // Find which entry this button belongs to
    for (int i = 0; i < m_colorEntries.size(); ++i) {
        if (m_colorEntries[i].button == btn) {
            QColor newColor = QColorDialog::getColor(m_colorEntries[i].color, this,
                tr("Choose color for %1").arg(m_settings->getFileTypeDisplayName(m_colorEntries[i].typeKey)));
            if (newColor.isValid()) {
                m_colorEntries[i].color = newColor;
                btn->setStyleSheet(
                    QString("background-color: %1; border: 1px solid #999; border-radius: 3px;").arg(newColor.name()));

                // Update sample label in the colors tab
                QWidget *colorsTab = m_tabWidget->widget(1);
                if (colorsTab) {
                    QList<QLabel*> labels = colorsTab->findChildren<QLabel*>();
                    for (QLabel *lbl : labels) {
                        if (lbl->property("colorEntryIndex").toInt() == i) {
                            lbl->setStyleSheet(QString("color: %1; font-weight: bold;").arg(newColor.name()));
                            break;
                        }
                    }
                }
            }
            break;
        }
    }
}