#ifndef SETTINGSDIALOG_H
#define SETTINGSDIALOG_H

#include <QDialog>
#include <QTabWidget>
#include <QSpinBox>
#include <QCheckBox>
#include <QComboBox>
#include <QPushButton>
#include <QLabel>
#include <QMap>
#include <QColor>

class SettingsManager;

class SettingsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SettingsDialog(SettingsManager *settings, QWidget *parent = nullptr);

signals:
    void settingsApplied();

private slots:
    void onOkClicked();
    void onApplyClicked();
    void onColorButtonClicked();
    void onBrowseMonospaceFont();
    void updateMonospacePreview();

private:
    void setupFontsTab();
    void setupColorsTab();
    void setupGeneralTab();
    void loadSettings();
    void applySettings();

    SettingsManager *m_settings;

    // Font tab
    QSpinBox *m_menuFontSize;
    QCheckBox *m_menuFontBold;
    QSpinBox *m_toolbarFontSize;
    QCheckBox *m_toolbarFontBold;
    QSpinBox *m_fileListFontSize;
    QCheckBox *m_fileListFontBold;
    QComboBox *m_monospaceFamilyCombo;
    QSpinBox *m_monospaceFontSize;
    QLabel *m_monospacePreview;

    // Colors tab
    struct ColorEntry {
        QString typeKey;
        QPushButton *button;
        QColor color;
    };
    QList<ColorEntry> m_colorEntries;

    // General tab
    QComboBox *m_languageCombo;
    QCheckBox *m_showHiddenCheck;

    QTabWidget *m_tabWidget;
};

#endif // SETTINGSDIALOG_H