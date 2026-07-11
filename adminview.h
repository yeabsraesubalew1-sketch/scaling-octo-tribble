// adminview.h
#ifndef ADMINVIEW_H
#define ADMINVIEW_H

#include <QWidget>
#include <QTabWidget>
#include <QTableWidget>
#include <QStackedWidget>
#include <QComboBox>
#include <QLineEdit>
#include <QSpinBox>
#include <QCheckBox>
#include <QPushButton>
#include <QLabel>
#include <QGroupBox>
#include "db_manager.h"
#include "scheduler.h"

class AdminView : public QWidget
{
    Q_OBJECT

public:
    explicit AdminView(DbManager *db, QWidget *parent = nullptr);
    void refresh(); // reload all tables from DB

signals:
    void logoutRequested();

private slots:
    // Tab 1 — records
    void onRecordTypeChanged(int index);
    void onAddDept();
    void onAddInstructor();
    void onAddCourse();
    void onDeleteRecord();
    void onImportCSV();
    void onDownloadSampleCSV();
    void onSearchChanged(const QString &text);

    // Tab 2 — relationships
    void onRelDeptChanged(int index);
    void onAddRelationship();
    void onDeleteAssignment();

    // Tab 3 — scheduler
    void onGenerateSchedule();
    void onExportSchedulePdf();
    void onResetDb();
    void onViewDeptChanged(int index);
    void onViewYearChanged(int index);
    void onViewSectionChanged(int index);

private:
    // ── UI builders ──────────
    QWidget *buildTab1();
    QWidget *buildTab2();
    QWidget *buildTab3();

    // ── Tab 1 helpers ────────
    void refreshDeptTable(const QString &filter = "");
    void refreshInstructorTable(const QString &filter = "");
    void refreshCourseTable(const QString &filter = "");

    // ── Tab 2 helpers ────────
    void refreshAssignmentTable();
    void refreshRelYearCombo();
    void refreshRelSectionCombo();

    // ── Tab 3 helpers ────────
    void refreshScheduleGrid();
    void buildScheduleGrid(QWidget *parent);
    void populateViewCombos();
    void refreshViewYearCombo(const QString &deptId);
    void refreshViewSectionCombo(const QString &deptId, int year);

    void showFeedback(const QString &msg, bool success);

    // ── Shared ─────
    DbManager *m_db;
    QTabWidget *m_tabs = nullptr;
    QLabel *m_feedbackLabel = nullptr;

    // ── Tab 1 widgets ─────────
    QComboBox *m_recordTypeCombo = nullptr;
    QStackedWidget *m_formStack = nullptr;
    QTableWidget *m_recordTable = nullptr;
    QLineEdit *m_searchEdit = nullptr;

    // Dept form
    QLineEdit *m_deptIdEdit = nullptr;
    QLineEdit *m_deptNameEdit = nullptr;
    QComboBox *m_deptDurCombo = nullptr;
    QSpinBox *m_deptSectionSpin = nullptr;

    // Instructor form
    QLineEdit *m_instNameEdit = nullptr;
    QLineEdit *m_instUserEdit = nullptr;
    QLineEdit *m_instPassEdit = nullptr;
    QSpinBox *m_instHoursSpin = nullptr;

    // Course form
    QLineEdit *m_courseCodeEdit = nullptr;
    QLineEdit *m_courseTitleEdit = nullptr;
    QCheckBox *m_courseHasLabChk = nullptr;
    QComboBox *m_courseLectCombo = nullptr;

    // ── Tab 2 widgets ─────────
    QComboBox *m_relDeptCombo = nullptr;
    QComboBox *m_relYearCombo = nullptr;
    QComboBox *m_relSecCombo = nullptr;
    QComboBox *m_relCourseCombo = nullptr;
    QComboBox *m_relInstCombo = nullptr;
    QTableWidget *m_assignTable = nullptr;

    // ── Tab 3 widgets ─────────
    QLabel *m_genResultLabel = nullptr;
    QComboBox *m_viewDeptCombo = nullptr;
    QComboBox *m_viewYearCombo = nullptr;
    QComboBox *m_viewSecCombo = nullptr;
    QTableWidget *m_scheduleTable = nullptr;
    QWidget *m_schedulePanel = nullptr;
};

#endif // ADMINVIEW_H
