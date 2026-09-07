// Integration test for ProcessDialog: real ps/ss data collected on the
// worker thread must reach the table (offscreen platform).
#include <QtTest>
#include <QPushButton>
#include "processdialog.h"

class ProcessDialogTest : public QObject
{
    Q_OBJECT

private slots:
    void listsProcesses();
    void treeToggleSurvives();

private:
    static QPushButton *treeButton(ProcessDialog &dlg)
    {
        // The tree toggle is the only checkable button in the dialog.
        for (QPushButton *b : dlg.findChildren<QPushButton *>())
            if (b->isCheckable())
                return b;
        return nullptr;
    }
};

void ProcessDialogTest::listsProcesses()
{
    ProcessDialog dlg;
    // The worker's first collect() round-trips through the event loop.
    QTRY_VERIFY_WITH_TIMEOUT(dlg.rowCount() > 0, 15000);
}

void ProcessDialogTest::treeToggleSurvives()
{
    ProcessDialog dlg;
    QTRY_VERIFY_WITH_TIMEOUT(dlg.rowCount() > 0, 15000);

    QPushButton *btn = treeButton(dlg);
    QVERIFY(btn);
    btn->setChecked(true);   // switch to tree grouping
    QTest::qWait(200);
    btn->setChecked(false);  // back to the flat table
    QVERIFY(dlg.rowCount() > 0);
}

QTEST_MAIN(ProcessDialogTest)
#include "processdialog_test.moc"
