// adminview.cpp
#include "adminview.h"
#include "pdf_exporter.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGridLayout>
#include <QStackedWidget>
#include <QGroupBox>
#include <QScrollArea>
#include <QHeaderView>
#include <QFileDialog>
#include <QMessageBox>
#include <QTextStream>
#include <QFile>
#include <QDateTime>
#include <QFrame>
#include <QSplitter>
#include <QSet>
#include <QRegularExpression>

using namespace std;

static const QString NAVY = "#0F172A";
static const QString BLUE = "#0EA5E9";
static const QString DANGER = "#DC2626";

static void applyReadableControlStyle(QWidget *root)
{
    root->setStyleSheet(
        "QLineEdit, QComboBox, QSpinBox { color:#111827; background:white; }"
        "QLineEdit::placeholderText { color:#9CA3AF; }"
        "QComboBox QAbstractItemView, QTableWidget QAbstractItemView, QListWidget QAbstractItemView { color:#111827; background:white; }"
        "QTableWidget, QListWidget { color:#111827; background:white; }"
        "QTableWidget::item, QListWidget::item { color:#111827; }"
        "QTableWidget::item:selected, QListWidget::item:selected { color:#0C4A6E; background:#E0F2FE; }");
}

// ─── Helpers for styled labels / buttons ──

static QLabel *makeFieldLabel(const QString &text)
{
    QLabel *l = new QLabel(text);
    l->setStyleSheet("font-size:7pt;font-weight:bold;color:#6B7280;text-transform:uppercase;letter-spacing:1px;");
    return l;
}

static QPushButton *makePrimaryBtn(const QString &text)
{
    QPushButton *b = new QPushButton(text);
    b->setStyleSheet(QString(
                         "QPushButton { background:%1; color:white; border:none; padding:7px 12px;"
                         "font-weight:bold;font-size:8pt;text-transform:uppercase;letter-spacing:1px; }"
                         "QPushButton:hover { background:#2C5282; }"
                         "QPushButton:disabled { background:#94A3B8; }")
                         .arg(BLUE));
    return b;
}

static QPushButton *makeDangerBtn(const QString &text)
{
    QPushButton *b = new QPushButton(text);
    b->setStyleSheet(QString(
                         "QPushButton { background:%1; color:white; border:none; padding:7px 12px;"
                         "font-weight:bold;font-size:8pt;text-transform:uppercase;letter-spacing:1px; }"
                         "QPushButton:hover { background:#C53030; }")
                         .arg(DANGER));
    return b;
}

// ─── Construction ──

AdminView::AdminView(DbManager *db, QWidget *parent)
    : QWidget(parent), m_db(db)
{
    applyReadableControlStyle(this);
    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // Top control strip
    QWidget *strip = new QWidget;
    strip->setStyleSheet(QString("background:%1; border-bottom:4px solid %2;").arg(NAVY, BLUE));
    strip->setFixedHeight(72);
    QHBoxLayout *sl = new QHBoxLayout(strip);
    sl->setContentsMargins(20, 0, 20, 0);

    QLabel *title = new QLabel(
        "<b style='font-size:11pt;color:white;'>University Registrar Terminal</b><br>"
        "<span style='font-size:7pt;color:#7DD3FC;letter-spacing:2px;font-family:monospace;'>"
        "AUTHORITY CORE: ACADEMIC DEAN / REGISTRAR</span>");
    title->setTextFormat(Qt::RichText);

    sl->addWidget(title);
    sl->addStretch();

    QPushButton *resetBtn = new QPushButton("⟳  Restore Seeds");
    resetBtn->setStyleSheet(
        "QPushButton { background:rgba(255,255,255,0.08); color:white; border:1px solid #7DD3FC;"
        "padding:6px 14px; font-weight:bold;font-size:8pt;border-radius:2px; }"
        "QPushButton:hover { background:rgba(255,255,255,0.15); }");
    connect(resetBtn, &QPushButton::clicked, this, &AdminView::onResetDb);

    QPushButton *logoutBtn = makeDangerBtn("Logout");
    connect(logoutBtn, &QPushButton::clicked, this, &AdminView::logoutRequested);

    sl->addWidget(resetBtn);
    sl->addSpacing(8);
    sl->addWidget(logoutBtn);

    root->addWidget(strip);

    // Feedback bar (hidden until needed)
    m_feedbackLabel = new QLabel;
    m_feedbackLabel->setWordWrap(true);
    m_feedbackLabel->setFixedHeight(0);
    m_feedbackLabel->hide();
    root->addWidget(m_feedbackLabel);

    // Tab widget
    m_tabs = new QTabWidget;
    m_tabs->setContentsMargins(0, 0, 0, 0);
    root->addWidget(m_tabs, 1);

    m_tabs->addTab(buildTab1(), "   Database Records  ");
    m_tabs->addTab(buildTab2(), "   Workload Allocations  ");
    m_tabs->addTab(buildTab3(), "   Solver Engine  ");
}

// ═════════════════════════════════════════════════════════════════════════════
// TAB 1 — Database Records
// ═════════════════════════════════════════════════════════════════════════════

QWidget *AdminView::buildTab1()
{
    QWidget *tab = new QWidget;
    QHBoxLayout *lay = new QHBoxLayout(tab);
    lay->setContentsMargins(16, 16, 16, 16);
    lay->setSpacing(16);

    // ── Left: form panel ──────
    QGroupBox *formBox = new QGroupBox("Insert Database Entity");
    formBox->setFixedWidth(300);
    QVBoxLayout *fl = new QVBoxLayout(formBox);
    fl->setSpacing(10);

    fl->addWidget(makeFieldLabel("Database Table"));
    m_recordTypeCombo = new QComboBox;
    m_recordTypeCombo->addItem("Departments (Branches)", 0);
    m_recordTypeCombo->addItem("Instructors & Faculty", 1);
    m_recordTypeCombo->addItem("Course Catalog", 2);
    fl->addWidget(m_recordTypeCombo);

    // ── Stacked forms ─────────
    m_formStack = new QStackedWidget;

    // Page 0: Department
    QWidget *deptPage = new QWidget;
    QVBoxLayout *dpl = new QVBoxLayout(deptPage);
    dpl->setContentsMargins(0, 0, 0, 0);
    dpl->setSpacing(8);
    dpl->addWidget(makeFieldLabel("Department Code (ID)"));
    m_deptIdEdit = new QLineEdit;
    m_deptIdEdit->setPlaceholderText("e.g. SE, CS, DS");
    dpl->addWidget(m_deptIdEdit);
    dpl->addWidget(makeFieldLabel("Full Department Name"));
    m_deptNameEdit = new QLineEdit;
    m_deptNameEdit->setPlaceholderText("e.g. Software Engineering");
    dpl->addWidget(m_deptNameEdit);
    dpl->addWidget(makeFieldLabel("Years of Study Duration"));
    m_deptDurCombo = new QComboBox;
    m_deptDurCombo->addItem("3 Years (Short program)", 3);
    m_deptDurCombo->addItem("4 Years (Standard Bachelor)", 4);
    m_deptDurCombo->addItem("5 Years (Engineering program)", 5);
    m_deptDurCombo->setCurrentIndex(1);
    dpl->addWidget(m_deptDurCombo);

    dpl->addWidget(makeFieldLabel("Sections Per Year (max 5)"));
    m_deptSectionSpin = new QSpinBox;
    m_deptSectionSpin->setRange(1, 5);
    m_deptSectionSpin->setValue(3);
    dpl->addWidget(m_deptSectionSpin);
    QPushButton *addDeptBtn = makePrimaryBtn("Insert Department Row");
    connect(addDeptBtn, &QPushButton::clicked, this, &AdminView::onAddDept);
    dpl->addWidget(addDeptBtn);
    dpl->addStretch();

    // Page 1: Instructor
    QWidget *instPage = new QWidget;
    QVBoxLayout *ipl = new QVBoxLayout(instPage);
    ipl->setContentsMargins(0, 0, 0, 0);
    ipl->setSpacing(8);
    ipl->addWidget(makeFieldLabel("Instructor Full Name"));
    m_instNameEdit = new QLineEdit;
    m_instNameEdit->setPlaceholderText("e.g. Dr. Abebe Kebede");
    ipl->addWidget(m_instNameEdit);
    ipl->addWidget(makeFieldLabel("Username"));
    m_instUserEdit = new QLineEdit;
    m_instUserEdit->setPlaceholderText("abebe");
    ipl->addWidget(m_instUserEdit);
    ipl->addWidget(makeFieldLabel("Password"));
    m_instPassEdit = new QLineEdit;
    m_instPassEdit->setEchoMode(QLineEdit::Password);
    m_instPassEdit->setPlaceholderText("Password");
    ipl->addWidget(m_instPassEdit);
    ipl->addWidget(makeFieldLabel("Max Hours/Week (standard 12-16)"));
    m_instHoursSpin = new QSpinBox;
    m_instHoursSpin->setRange(1, 40);
    m_instHoursSpin->setValue(16);
    m_instHoursSpin->setMinimumWidth(150);
    m_instHoursSpin->setStyleSheet(
        "QSpinBox { color:#111827; background:white; padding-right: 22px; }"
        "QSpinBox::up-button, QSpinBox::down-button { width: 22px; border-left: 1px solid #D1D5DB; background: #F8FAFC; }"
        "QSpinBox::up-button:hover, QSpinBox::down-button:hover { background: #E5E7EB; }"
        "QSpinBox::up-arrow, QSpinBox::down-arrow { width: 7px; height: 7px; }");
    ipl->addWidget(m_instHoursSpin);
    QPushButton *addInstBtn = makePrimaryBtn("Register Instructor");
    connect(addInstBtn, &QPushButton::clicked, this, &AdminView::onAddInstructor);
    ipl->addWidget(addInstBtn);
    ipl->addStretch();

    // Page 2: Course
    QWidget *coursePage = new QWidget;
    QVBoxLayout *cpl = new QVBoxLayout(coursePage);
    cpl->setContentsMargins(0, 0, 0, 0);
    cpl->setSpacing(8);
    cpl->addWidget(makeFieldLabel("Course Code"));
    m_courseCodeEdit = new QLineEdit;
    m_courseCodeEdit->setPlaceholderText("e.g. CoSc-2011");
    cpl->addWidget(m_courseCodeEdit);
    cpl->addWidget(makeFieldLabel("Course Title"));
    m_courseTitleEdit = new QLineEdit;
    m_courseTitleEdit->setPlaceholderText("e.g. Data Structures");
    cpl->addWidget(m_courseTitleEdit);
    m_courseHasLabChk = new QCheckBox("Has Labs? (adds 3 lab hours)");
    m_courseHasLabChk->setStyleSheet("font-size:9pt; font-weight:bold; color:#111827;");
    cpl->addWidget(m_courseHasLabChk);
    cpl->addWidget(makeFieldLabel("Lecture Hours"));
    m_courseLectCombo = new QComboBox;
    m_courseLectCombo->addItem("1 Lecture Hour", 1);
    m_courseLectCombo->addItem("2 Lecture Hours (Standard pair)", 2);
    m_courseLectCombo->addItem("3 Lecture Hours (Triple credits)", 3);
    m_courseLectCombo->setCurrentIndex(1);
    cpl->addWidget(m_courseLectCombo);
    QPushButton *addCourseBtn = makePrimaryBtn("Insert Course Row");
    connect(addCourseBtn, &QPushButton::clicked, this, &AdminView::onAddCourse);
    cpl->addWidget(addCourseBtn);
    cpl->addStretch();

    m_formStack->addWidget(deptPage);
    m_formStack->addWidget(instPage);
    m_formStack->addWidget(coursePage);
    fl->addWidget(m_formStack);

    // CSV import section
    QFrame *divider = new QFrame;
    divider->setFrameShape(QFrame::HLine);
    divider->setStyleSheet("color:#E5E7EB;");
    fl->addWidget(divider);

    fl->addWidget(makeFieldLabel("Bulk Load via CSV"));
    QPushButton *importBtn = new QPushButton("📂  Upload CSV File");
    importBtn->setStyleSheet(
        "QPushButton { background:#F9FAFB; color:#374151; border:2px dashed #D1D5DB; "
        "padding:10px; font-size:8pt; border-radius:2px; }"
        "QPushButton:hover { border-color:#0EA5E9; color:#0F172A; }");
    connect(importBtn, &QPushButton::clicked, this, &AdminView::onImportCSV);
    fl->addWidget(importBtn);

    QPushButton *sampleBtn = new QPushButton("Download Sample CSV Template");
    sampleBtn->setStyleSheet(
        "QPushButton { background:transparent; color:#0EA5E9; border:none; "
        "font-size:8pt; font-weight:bold; text-decoration:underline; }");
    connect(sampleBtn, &QPushButton::clicked, this, &AdminView::onDownloadSampleCSV);
    fl->addWidget(sampleBtn);

    lay->addWidget(formBox);

    // ── Right: table panel ─────
    QWidget *tablePanel = new QWidget;
    QVBoxLayout *tpl = new QVBoxLayout(tablePanel);
    tpl->setContentsMargins(0, 0, 0, 0);
    tpl->setSpacing(8);

    QHBoxLayout *searchRow = new QHBoxLayout;
    QLabel *tableTitle = new QLabel("Departments Catalog");
    tableTitle->setStyleSheet("font-size:11pt;font-weight:bold;color:#1E293B;");
    m_searchEdit = new QLineEdit;
    m_searchEdit->setPlaceholderText("Quick search tables...");
    m_searchEdit->setFixedWidth(200);
    m_searchEdit->setStyleSheet("QLineEdit { border:1px solid #D1D5DB; padding:5px 8px; border-radius:2px; }");
    connect(m_searchEdit, &QLineEdit::textChanged, this, &AdminView::onSearchChanged);

    searchRow->addWidget(tableTitle);
    searchRow->addStretch();
    searchRow->addWidget(m_searchEdit);
    tpl->addLayout(searchRow);

    m_recordTable = new QTableWidget;
    m_recordTable->setAlternatingRowColors(true);
    m_recordTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_recordTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_recordTable->horizontalHeader()->setStretchLastSection(false);
    m_recordTable->verticalHeader()->hide();
    tpl->addWidget(m_recordTable, 1);

    QPushButton *deleteBtn = makeDangerBtn("🗑  Delete Selected Row");
    connect(deleteBtn, &QPushButton::clicked, this, &AdminView::onDeleteRecord);
    tpl->addWidget(deleteBtn, 0, Qt::AlignRight);

    lay->addWidget(tablePanel, 1);

    connect(m_recordTypeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &AdminView::onRecordTypeChanged);

    return tab;
}

// ═════════════════════════════════════════════════════════════════════════════
// TAB 2 — Relationships
// ═════════════════════════════════════════════════════════════════════════════

QWidget *AdminView::buildTab2()
{
    QWidget *tab = new QWidget;
    QHBoxLayout *lay = new QHBoxLayout(tab);
    lay->setContentsMargins(16, 16, 16, 16);
    lay->setSpacing(16);

    // ── Left: assignment form ──
    QGroupBox *formBox = new QGroupBox("Link Course Assignment");
    formBox->setFixedWidth(300);
    QVBoxLayout *fl = new QVBoxLayout(formBox);
    fl->setSpacing(8);

    fl->addWidget(makeFieldLabel("Target Department"));
    m_relDeptCombo = new QComboBox;
    fl->addWidget(m_relDeptCombo);

    QHBoxLayout *yearSecRow = new QHBoxLayout;
    QWidget *yearWidget = new QWidget;
    QVBoxLayout *ywl = new QVBoxLayout(yearWidget);
    ywl->setContentsMargins(0, 0, 0, 0);
    ywl->setSpacing(4);
    ywl->addWidget(makeFieldLabel("Year (Excl. Fresh)"));
    m_relYearCombo = new QComboBox;
    ywl->addWidget(m_relYearCombo);

    QWidget *secWidget = new QWidget;
    QVBoxLayout *swl = new QVBoxLayout(secWidget);
    swl->setContentsMargins(0, 0, 0, 0);
    swl->setSpacing(4);
    swl->addWidget(makeFieldLabel("Section"));
    m_relSecCombo = new QComboBox;
    swl->addWidget(m_relSecCombo);

    yearSecRow->addWidget(yearWidget);
    yearSecRow->addWidget(secWidget);
    fl->addLayout(yearSecRow);

    fl->addWidget(makeFieldLabel("Choose Course from Catalog"));
    m_relCourseCombo = new QComboBox;
    fl->addWidget(m_relCourseCombo);

    fl->addWidget(makeFieldLabel("Assign Faculty Instructor"));
    m_relInstCombo = new QComboBox;
    fl->addWidget(m_relInstCombo);

    QPushButton *commitBtn = makePrimaryBtn("Commit Relationship Mapping");
    connect(commitBtn, &QPushButton::clicked, this, &AdminView::onAddRelationship);
    fl->addWidget(commitBtn);
    fl->addStretch();

    lay->addWidget(formBox);

    // ── Right: assignment table ─────
    QWidget *tablePanel = new QWidget;
    QVBoxLayout *tpl = new QVBoxLayout(tablePanel);
    tpl->setContentsMargins(0, 0, 0, 0);
    tpl->setSpacing(8);

    QLabel *tTitle = new QLabel("Course Assignment Allocations");
    tTitle->setStyleSheet("font-size:11pt;font-weight:bold;color:#1E293B;");
    tpl->addWidget(tTitle);

    m_assignTable = new QTableWidget;
    m_assignTable->setAlternatingRowColors(true);
    m_assignTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_assignTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_assignTable->verticalHeader()->hide();
    m_assignTable->horizontalHeader()->setStretchLastSection(true);
    tpl->addWidget(m_assignTable, 1);

    QPushButton *deleteAssignBtn = makeDangerBtn("🗑  Delete Selected Mapping");
    connect(deleteAssignBtn, &QPushButton::clicked, this, &AdminView::onDeleteAssignment);
    tpl->addWidget(deleteAssignBtn, 0, Qt::AlignRight);

    lay->addWidget(tablePanel, 1);

    connect(m_relDeptCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &AdminView::onRelDeptChanged);

    return tab;
}

// ═════════════════════════════════════════════════════════════════════════════
// TAB 3 — Scheduler
// ═════════════════════════════════════════════════════════════════════════════

QWidget *AdminView::buildTab3()
{
    QWidget *tab = new QWidget;
    QVBoxLayout *lay = new QVBoxLayout(tab);
    lay->setContentsMargins(16, 16, 16, 16);
    lay->setSpacing(16);

    // Header strip
    QFrame *headerStrip = new QFrame;
    headerStrip->setStyleSheet("background:#F8FAFC; border:1px solid #E2E8F0; border-radius:2px;");
    QHBoxLayout *hl = new QHBoxLayout(headerStrip);
    hl->setContentsMargins(16, 12, 16, 12);

    QVBoxLayout *descLayout = new QVBoxLayout;
    QLabel *sTitle = new QLabel("University Schedule Conflict Solver");
    sTitle->setStyleSheet("font-size:11pt;font-weight:bold;color:#1E293B;");
    QLabel *sDesc = new QLabel(
        "Generates a conflict-free scheduling timetable matching all faculty workloads "
        "and lab restrictions. All slots adhere to lunch gaps and contiguous session requirements.");
    sDesc->setWordWrap(true);
    sDesc->setStyleSheet("font-size:9pt; color:#64748B;");
    descLayout->addWidget(sTitle);
    descLayout->addWidget(sDesc);
    hl->addLayout(descLayout, 1);

    QPushButton *genBtn = new QPushButton("🗓  Generate Master Schedule");
    genBtn->setStyleSheet(QString(
                              "QPushButton { background:%1; color:white; border:none; padding:12px 20px; "
                              "font-weight:bold;font-size:9pt;text-transform:uppercase;letter-spacing:1px; border-radius:2px; }"
                              "QPushButton:hover { background:#2C5282; }")
                              .arg(NAVY));
    genBtn->setMinimumWidth(220);
    connect(genBtn, &QPushButton::clicked, this, &AdminView::onGenerateSchedule);
    hl->addWidget(genBtn, 0, Qt::AlignVCenter);

    QPushButton *pdfBtn = new QPushButton("⬇  Download PDF Report");
    pdfBtn->setStyleSheet(
        "QPushButton { background:#0F766E; color:white; border:none; padding:12px 20px; "
        "font-weight:bold;font-size:9pt;text-transform:uppercase;letter-spacing:1px; border-radius:2px; }"
        "QPushButton:hover { background:#115E59; }");
    pdfBtn->setMinimumWidth(220);
    connect(pdfBtn, &QPushButton::clicked, this, &AdminView::onExportSchedulePdf);
    hl->addWidget(pdfBtn, 0, Qt::AlignVCenter);

    lay->addWidget(headerStrip);

    // Result label
    m_genResultLabel = new QLabel;
    m_genResultLabel->setWordWrap(true);
    m_genResultLabel->hide();
    lay->addWidget(m_genResultLabel);

    // ── Schedule viewer panel ──────
    m_schedulePanel = new QWidget;
    QVBoxLayout *spl = new QVBoxLayout(m_schedulePanel);
    spl->setContentsMargins(0, 0, 0, 0);
    spl->setSpacing(8);
    m_schedulePanel->hide();

    // Filter row
    QFrame *filterFrame = new QFrame;
    filterFrame->setStyleSheet("background:#F9FAFB; border:1px solid #E2E8F0; border-radius:2px;");
    QHBoxLayout *flay = new QHBoxLayout(filterFrame);
    flay->setContentsMargins(12, 8, 12, 8);
    flay->setSpacing(10);

    flay->addWidget(makeFieldLabel("Filter Section:"));
    m_viewDeptCombo = new QComboBox;
    m_viewDeptCombo->setMinimumWidth(180);
    m_viewYearCombo = new QComboBox;
    m_viewYearCombo->setMinimumWidth(90);
    m_viewSecCombo = new QComboBox;
    m_viewSecCombo->setMinimumWidth(90);
    flay->addWidget(m_viewDeptCombo);
    flay->addWidget(m_viewYearCombo);
    flay->addWidget(m_viewSecCombo);
    flay->addStretch();

    // Legend
    flay->addWidget(makeFieldLabel("Legend:"));
    QLabel *lecLeg = new QLabel("  Lecture  ");
    lecLeg->setStyleSheet("background:#E0F2FE; border-left:3px solid #0EA5E9; padding:2px 6px; font-size:8pt;");
    QLabel *labLeg = new QLabel("  Lab Block  ");
    labLeg->setStyleSheet("background:#FEF3C7; border-left:3px solid #F59E0B; padding:2px 6px; font-size:8pt;");
    flay->addWidget(lecLeg);
    flay->addWidget(labLeg);

    spl->addWidget(filterFrame);

    // Timetable grid
    m_scheduleTable = new QTableWidget(8, 6);
    m_scheduleTable->setAlternatingRowColors(false);
    m_scheduleTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_scheduleTable->verticalHeader()->setVisible(false);
    m_scheduleTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_scheduleTable->setHorizontalHeaderLabels(
        {"Time / Period", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday"});
    m_scheduleTable->verticalHeader()->setDefaultSectionSize(60);
    spl->addWidget(m_scheduleTable, 1);

    lay->addWidget(m_schedulePanel, 1);
    lay->addStretch();

    connect(m_viewDeptCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &AdminView::onViewDeptChanged);
    connect(m_viewYearCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &AdminView::onViewYearChanged);
    connect(m_viewSecCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &AdminView::onViewSectionChanged);

    return tab;
}

// ─── refresh() ────

void AdminView::refresh()
{
    // Tab 1
    onRecordTypeChanged(m_recordTypeCombo->currentIndex());

    // Tab 2 combos
    m_relDeptCombo->blockSignals(true);
    m_relDeptCombo->clear();
    for (auto &d : m_db->getDepartments())
        m_relDeptCombo->addItem(QString("%1 (%2)").arg(d.name, d.id), d.id);
    m_relDeptCombo->blockSignals(false);

    m_relCourseCombo->clear();
    for (auto &c : m_db->getCourses())
        m_relCourseCombo->addItem(
            QString("%1: %2 (%3 hrs)").arg(c.code, c.title).arg(c.lectureHours + (c.hasLab ? c.labHours : 0)),
            c.code);

    m_relInstCombo->clear();
    for (auto &i : m_db->getInstructors())
    {
        // Compute current load
        int load = 0;
        for (auto &a : m_db->getAssignments())
        {
            if (a.instructorId == i.id)
            {
                for (auto &c : m_db->getCourses())
                {
                    if (c.code == a.courseCode)
                        load += c.lectureHours + (c.hasLab ? c.labHours : 0);
                }
            }
        }
        m_relInstCombo->addItem(
            QString("%1 - load: %2/%3 hrs").arg(i.name).arg(load).arg(i.maxHoursPerWeek),
            i.id);
    }

    onRelDeptChanged(0);
    refreshAssignmentTable();

    // Tab 3
    populateViewCombos();
    refreshScheduleGrid();
}

// ─── Tab 1 slots ──

void AdminView::onRecordTypeChanged(int index)
{
    m_formStack->setCurrentIndex(index);
    m_searchEdit->clear();

    if (index == 0)
        refreshDeptTable();
    else if (index == 1)
        refreshInstructorTable();
    else
        refreshCourseTable();
}

void AdminView::refreshDeptTable(const QString &filter)
{
    auto depts = m_db->getDepartments();
    QStringList headers = {"Dept Code", "Department Name", "Duration", "Sections"};
    m_recordTable->setColumnCount(headers.size());
    m_recordTable->setHorizontalHeaderLabels(headers);
    m_recordTable->setRowCount(0);

    for (auto &d : depts)
    {
        if (!filter.isEmpty() &&
            !d.id.contains(filter, Qt::CaseInsensitive) &&
            !d.name.contains(filter, Qt::CaseInsensitive))
            continue;

        int row = m_recordTable->rowCount();
        m_recordTable->insertRow(row);
        QTableWidgetItem *idItem = new QTableWidgetItem(d.id);
        idItem->setData(Qt::UserRole, d.id);
        m_recordTable->setItem(row, 0, idItem);
        m_recordTable->setItem(row, 1, new QTableWidgetItem(d.name));
        m_recordTable->setItem(row, 2, new QTableWidgetItem(QString("%1 Years").arg(d.durationYears)));
        m_recordTable->setItem(row, 3, new QTableWidgetItem(QString::number(d.sectionCount)));
    }
    m_recordTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
}

void AdminView::refreshInstructorTable(const QString &filter)
{
    auto insts = m_db->getInstructors();
    QStringList headers = {"#", "Instructor Name", "Username", "Max Hrs/Wk"};
    m_recordTable->setColumnCount(headers.size());
    m_recordTable->setHorizontalHeaderLabels(headers);
    m_recordTable->setRowCount(0);

    for (auto &i : insts)
    {
        if (!filter.isEmpty() &&
            !i.name.contains(filter, Qt::CaseInsensitive) &&
            !i.username.contains(filter, Qt::CaseInsensitive))
            continue;

        int row = m_recordTable->rowCount();
        m_recordTable->insertRow(row);
        QTableWidgetItem *numItem = new QTableWidgetItem(QString::number(row + 1));
        numItem->setData(Qt::UserRole, i.id);
        m_recordTable->setItem(row, 0, numItem);
        m_recordTable->setItem(row, 1, new QTableWidgetItem(i.name));
        m_recordTable->setItem(row, 2, new QTableWidgetItem(i.username));
        m_recordTable->setItem(row, 3, new QTableWidgetItem(QString("%1 slots").arg(i.maxHoursPerWeek)));
    }
    m_recordTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
}

void AdminView::refreshCourseTable(const QString &filter)
{
    auto courses = m_db->getCourses();
    QStringList headers = {"Code", "Course Title", "Lab?", "Lecture Hrs", "Total Hrs"};
    m_recordTable->setColumnCount(headers.size());
    m_recordTable->setHorizontalHeaderLabels(headers);
    m_recordTable->setRowCount(0);

    for (auto &c : courses)
    {
        if (!filter.isEmpty() &&
            !c.code.contains(filter, Qt::CaseInsensitive) &&
            !c.title.contains(filter, Qt::CaseInsensitive))
            continue;

        int row = m_recordTable->rowCount();
        m_recordTable->insertRow(row);
        QTableWidgetItem *codeItem = new QTableWidgetItem(c.code);
        codeItem->setData(Qt::UserRole, c.code);
        m_recordTable->setItem(row, 0, codeItem);
        m_recordTable->setItem(row, 1, new QTableWidgetItem(c.title));
        m_recordTable->setItem(row, 2, new QTableWidgetItem(c.hasLab ? "Lab (3 hrs)" : "None"));
        m_recordTable->setItem(row, 3, new QTableWidgetItem(QString("%1 hrs").arg(c.lectureHours)));
        m_recordTable->setItem(row, 4, new QTableWidgetItem(QString("%1 hrs").arg(c.lectureHours + (c.hasLab ? c.labHours : 0))));
    }
    m_recordTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
}

void AdminView::onAddDept()
{
    QString id = m_deptIdEdit->text().trimmed().toUpper();
    QString name = m_deptNameEdit->text().trimmed();
    int dur = m_deptDurCombo->currentData().toInt();
    int sectionCount = m_deptSectionSpin->value();

    if (id.isEmpty() || name.isEmpty())
    {
        showFeedback("Department Code and Name are required.", false);
        return;
    }
    for (auto &d : m_db->getDepartments())
    {
        if (d.id.toLower() == id.toLower())
        {
            showFeedback("Department Code already exists! Please use a unique Code.", false);
            return;
        }
    }
    if (m_db->addDepartment({id, name, dur, sectionCount}))
    {
        showFeedback("Department added successfully.", true);
        m_deptIdEdit->clear();
        m_deptNameEdit->clear();
        m_deptSectionSpin->setValue(3);
        refreshDeptTable();
        refresh(); // update rel combos
    }
    else
    {
        showFeedback("Database error adding department.", false);
    }
}

void AdminView::onAddInstructor()
{
    QString name = m_instNameEdit->text().trimmed();
    QString user = m_instUserEdit->text().trimmed().toLower();
    QString pass = m_instPassEdit->text().trimmed();
    int maxH = m_instHoursSpin->value();

    if (name.isEmpty() || user.isEmpty() || pass.isEmpty())
    {
        showFeedback("All instructor fields are required.", false);
        return;
    }
    for (auto &i : m_db->getInstructors())
    {
        if (i.username.toLower() == user)
        {
            showFeedback("Instructor Username already exists!", false);
            return;
        }
    }
    if (m_db->addInstructor({QString(), name, user, pass, maxH}))
    {
        showFeedback("Instructor registered successfully.", true);
        m_instNameEdit->clear();
        m_instUserEdit->clear();
        m_instPassEdit->clear();
        refreshInstructorTable();
        refresh();
    }
    else
    {
        showFeedback("Database error adding instructor.", false);
    }
}

void AdminView::onAddCourse()
{
    QString code = m_courseCodeEdit->text().trimmed().toUpper();
    QString title = m_courseTitleEdit->text().trimmed();
    bool hasLab = m_courseHasLabChk->isChecked();
    int lectH = m_courseLectCombo->currentData().toInt();

    if (code.isEmpty() || title.isEmpty())
    {
        showFeedback("Course Code and Title are required.", false);
        return;
    }
    for (auto &c : m_db->getCourses())
    {
        if (c.code.toLower() == code.toLower())
        {
            showFeedback("Course Code already exists!", false);
            return;
        }
    }
    if (m_db->addCourse({code, title, hasLab, hasLab ? 3 : 0, lectH}))
    {
        showFeedback("Course registered successfully.", true);
        m_courseCodeEdit->clear();
        m_courseTitleEdit->clear();
        m_courseHasLabChk->setChecked(false);
        refreshCourseTable();
        refresh();
    }
    else
    {
        showFeedback("Database error adding course.", false);
    }
}

void AdminView::onDeleteRecord()
{
    int row = m_recordTable->currentRow();
    if (row < 0)
    {
        showFeedback("Select a row to delete.", false);
        return;
    }

    int type = m_recordTypeCombo->currentIndex();
    QTableWidgetItem *item = m_recordTable->item(row, 0);
    if (!item)
        return;
    QString id = item->data(Qt::UserRole).toString();

    if (QMessageBox::question(this, "Confirm Delete",
                              QString("Are you sure you want to delete '%1'? "
                                      "Related assignments will also be affected.")
                                  .arg(id)) != QMessageBox::Yes)
        return;

    if (type == 0)
        m_db->deleteDepartment(id);
    else if (type == 1)
        m_db->deleteInstructor(id);
    else
        m_db->deleteCourse(id);

    showFeedback("Record deleted successfully.", true);
    onRecordTypeChanged(type);
    refresh();
}

void AdminView::onSearchChanged(const QString &text)
{
    int type = m_recordTypeCombo->currentIndex();
    if (type == 0)
        refreshDeptTable(text);
    else if (type == 1)
        refreshInstructorTable(text);
    else
        refreshCourseTable(text);
}

// ─── CSV Import ────

void AdminView::onImportCSV()
{
    QString path = QFileDialog::getOpenFileName(this, "Open CSV File", "", "CSV Files (*.csv)");
    if (path.isEmpty())
        return;

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        showFeedback("Cannot open file: " + file.errorString(), false);
        return;
    }

    QTextStream in(&file);
    QString csvText = in.readAll();
    file.close();

    QStringList lines = csvText.split(QRegularExpression("\r?\n"), Qt::SkipEmptyParts);
    if (lines.size() < 2)
    {
        showFeedback("CSV is empty or missing data rows.", false);
        return;
    }

    QStringList header = lines[0].split(',');
    for (auto &h : header)
        h = h.trimmed().toLower();

    int type = m_recordTypeCombo->currentIndex();
    QString errOut;
    bool ok = false;

    if (type == 0)
    {
        // Departments: id,name,durationYears,sectionCount
        int iId = header.indexOf("id"), iName = header.indexOf("name"),
            iDur = header.indexOf("durationyears"), iSec = header.indexOf("sectioncount");
        if (iId < 0 || iName < 0 || iDur < 0 || iSec < 0)
        {
            showFeedback("Invalid header. Expected: id, name, durationYears, sectionCount", false);
            return;
        }
        QList<Department> depts;
        for (int i = 1; i < lines.size(); ++i)
        {
            QStringList row = lines[i].split(',');
            if (row.size() < 4)
            {
                showFeedback(QString("Row %1 insufficient columns.").arg(i + 1), false);
                return;
            }
            bool conv;
            int dur = row[iDur].trimmed().toInt(&conv);
            if (!conv || dur < 1 || dur > 8)
            {
                showFeedback(QString("Row %1 invalid durationYears.").arg(i + 1), false);
                return;
            }
            int secCount = row[iSec].trimmed().toInt(&conv);
            if (!conv || secCount < 1 || secCount > 5)
            {
                showFeedback(QString("Row %1 invalid sectionCount.").arg(i + 1), false);
                return;
            }
            depts.append({row[iId].trimmed().toUpper(), row[iName].trimmed(), dur, secCount});
        }
        ok = m_db->importDepartments(depts, errOut);
        if (ok)
            showFeedback(QString("Successfully imported %1 departments.").arg(depts.size()), true);
    }
    else if (type == 1)
    {
        // Instructors: name,username,password,maxHoursPerWeek
        int iName = header.indexOf("name"),
            iUser = header.indexOf("username"), iPass = header.indexOf("password"),
            iMax = header.indexOf("maxhoursperweek");
        if (iName < 0 || iUser < 0 || iPass < 0 || iMax < 0)
        {
            showFeedback("Invalid header. Expected: name, username, password, maxHoursPerWeek", false);
            return;
        }
        QList<Instructor> insts;
        for (int i = 1; i < lines.size(); ++i)
        {
            QStringList row = lines[i].split(',');
            if (row.size() < 4)
            {
                showFeedback(QString("Row %1 insufficient columns.").arg(i + 1), false);
                return;
            }
            bool conv;
            int maxH = row[iMax].trimmed().toInt(&conv);
            if (!conv || maxH < 1 || maxH > 40)
            {
                showFeedback(QString("Row %1 invalid maxHoursPerWeek.").arg(i + 1), false);
                return;
            }
            insts.append({QString(), row[iName].trimmed(),
                          row[iUser].trimmed().toLower(), row[iPass].trimmed(), maxH});
        }
        ok = m_db->importInstructors(insts, errOut);
        if (ok)
            showFeedback(QString("Successfully imported %1 instructors.").arg(insts.size()), true);
        // Courses: code,title,hasLab,labHours,lectureHours
        int iCode = header.indexOf("code"), iTitle = header.indexOf("title"),
            iHasLab = header.indexOf("haslab"), iLabH = header.indexOf("labhours"),
            iLectH = header.indexOf("lecturehours");
        if (iCode < 0 || iTitle < 0 || iHasLab < 0 || iLabH < 0 || iLectH < 0)
        {
            showFeedback("Invalid header. Expected: code, title, hasLab, labHours, lectureHours", false);
            return;
        }
        QList<Course> courses;
        for (int i = 1; i < lines.size(); ++i)
        {
            QStringList row = lines[i].split(',');
            if (row.size() < 5)
            {
                showFeedback(QString("Row %1 insufficient columns.").arg(i + 1), false);
                return;
            }
            QString hasLabStr = row[iHasLab].trimmed().toLower();
            bool hasLab = (hasLabStr == "true" || hasLabStr == "yes" || hasLabStr == "1");
            bool c1, c2;
            int labH = row[iLabH].trimmed().toInt(&c1);
            int lectH = row[iLectH].trimmed().toInt(&c2);
            if (!c1 || !c2)
            {
                showFeedback(QString("Row %1 invalid hours.").arg(i + 1), false);
                return;
            }
            courses.append({row[iCode].trimmed().toUpper(), row[iTitle].trimmed(), hasLab, labH, lectH});
        }
        ok = m_db->importCourses(courses, errOut);
        if (ok)
            showFeedback(QString("Successfully imported %1 courses.").arg(courses.size()), true);
    }

    if (!ok && !errOut.isEmpty())
        showFeedback(errOut, false);
    if (ok)
    {
        onRecordTypeChanged(type);
        refresh();
    }
}

void AdminView::onDownloadSampleCSV()
{
    int type = m_recordTypeCombo->currentIndex();
    QString content, fileName;

    if (type == 0)
    {
        content = "id,name,durationYears,sectionCount\n";
        content += "AI,Artificial Intelligence,4,3\n";
        content += "CY,Cybersecurity,4,4\n";
        fileName = "sample_departments.csv";
    }
    else if (type == 1)
    {
        content = "name,username,password,maxHoursPerWeek\n";
        content += "Yared Nigusu,yared,yared123,16\n";
        fileName = "sample_instructors.csv";
    }
    else
    {
        content = "code,title,hasLab,labHours,lectureHours\n";
        content += "AI-3011,Neural Networks,true,3,2\n";
        content += "CY-3021,Ethical Hacking,false,0,3\n";
        fileName = "sample_courses.csv";
    }

    QString path = QFileDialog::getSaveFileName(this, "Save Sample CSV", fileName, "CSV Files (*.csv)");
    if (path.isEmpty())
        return;

    QFile f(path);
    if (f.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        QTextStream out(&f);
        out << content;
        f.close();
        showFeedback("Sample CSV saved to: " + path, true);
    }
}

// ─── Tab 2 slots ──

void AdminView::onRelDeptChanged(int /*index*/)
{
    refreshRelYearCombo();
    refreshRelSectionCombo();
}

void AdminView::refreshRelYearCombo()
{
    QString deptId = m_relDeptCombo->currentData().toString();
    int dur = 4;
    for (auto &d : m_db->getDepartments())
        if (d.id == deptId)
        {
            dur = d.durationYears;
            break;
        }

    m_relYearCombo->blockSignals(true);
    m_relYearCombo->clear();
    for (int y = 2; y <= dur; ++y)
        m_relYearCombo->addItem(QString("Year %1").arg(y), y);
    m_relYearCombo->blockSignals(false);
}

void AdminView::refreshRelSectionCombo()
{
    QString deptId = m_relDeptCombo->currentData().toString();
    int sectionCount = 3;
    QList<Department> departments = m_db->getDepartments();
    for (int index = 0; index < departments.size(); ++index)
    {
        if (departments[index].id == deptId)
        {
            sectionCount = departments[index].sectionCount;
            break;
        }
    }

    m_relSecCombo->blockSignals(true);
    m_relSecCombo->clear();
    for (int index = 0; index < sectionCount && index < 5; ++index)
    {
        QString section = QString("Sec %1").arg(QChar('A' + index));
        m_relSecCombo->addItem(section, section);
    }
    m_relSecCombo->blockSignals(false);
}
void AdminView::refreshAssignmentTable()
{
    auto assignments = m_db->getAssignments();
    auto courses = m_db->getCourses();
    auto instructors = m_db->getInstructors();

    QStringList headers = {"Section Target", "Course Allocation", "Instructor", "Hours"};
    m_assignTable->setColumnCount(headers.size());
    m_assignTable->setHorizontalHeaderLabels(headers);
    m_assignTable->setRowCount(0);

    for (auto &a : assignments)
    {
        Course c;
        Instructor inst;
        for (auto &cr : courses)
            if (cr.code == a.courseCode)
                c = cr;
        for (auto &ir : instructors)
            if (ir.id == a.instructorId)
                inst = ir;

        int totalH = c.lectureHours + (c.hasLab ? c.labHours : 0);
        int row = m_assignTable->rowCount();
        m_assignTable->insertRow(row);

        QTableWidgetItem *sectionItem = new QTableWidgetItem(QString("%1 Y%2 (%3)").arg(a.departmentId).arg(a.year).arg(a.section));
        sectionItem->setData(Qt::UserRole, a.id);
        m_assignTable->setItem(row, 0, sectionItem);
        m_assignTable->setItem(row, 1, new QTableWidgetItem(QString("%1\n%2").arg(a.courseCode, c.title)));
        m_assignTable->setItem(row, 2, new QTableWidgetItem(inst.id.isEmpty() ? "Unassigned" : inst.name));
        m_assignTable->setItem(row, 3, new QTableWidgetItem(QString("%1 hrs%2").arg(totalH).arg(c.hasLab ? " (Lab)" : "")));
    }
    m_assignTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_assignTable->resizeRowsToContents();
}

void AdminView::onAddRelationship()
{
    QString deptId = m_relDeptCombo->currentData().toString();
    int year = m_relYearCombo->currentData().toInt();
    QString section = m_relSecCombo->currentData().toString();
    QString code = m_relCourseCombo->currentData().toString();
    QString instId = m_relInstCombo->currentData().toString();

    if (deptId.isEmpty() || code.isEmpty() || instId.isEmpty())
    {
        showFeedback("Please select Department, Course, and Instructor.", false);
        return;
    }

    // Duplicate check
    for (auto &a : m_db->getAssignments())
    {
        if (a.departmentId == deptId && a.year == year && a.section == section && a.courseCode == code)
        {
            showFeedback(QString("Course %1 is already assigned to %2 Year %3 (%4)!")
                             .arg(code, deptId)
                             .arg(year)
                             .arg(section),
                         false);
            return;
        }
    }

    // Instructor workload warning
    Course selC;
    for (auto &c : m_db->getCourses())
        if (c.code == code)
        {
            selC = c;
            break;
        }
    int addH = selC.lectureHours + (selC.hasLab ? selC.labHours : 0);

    int currentH = 0;
    for (auto &a : m_db->getAssignments())
    {
        if (a.instructorId == instId)
        {
            for (auto &c : m_db->getCourses())
                if (c.code == a.courseCode)
                    currentH += c.lectureHours + (c.hasLab ? c.labHours : 0);
        }
    }
    Instructor selInst;
    for (auto &i : m_db->getInstructors())
        if (i.id == instId)
        {
            selInst = i;
            break;
        }

    if (!selInst.id.isEmpty() && (currentH + addH) > selInst.maxHoursPerWeek)
    {
        if (QMessageBox::warning(this, "Workload Warning",
                                 QString("Warning: %1 is currently at %2 hrs. "
                                         "Adding %3 hrs exceeds their limit of %4 hrs/week.\n\n"
                                         "Override for testing? (Will fail scheduling verification.)")
                                     .arg(selInst.name)
                                     .arg(currentH)
                                     .arg(addH)
                                     .arg(selInst.maxHoursPerWeek),
                                 QMessageBox::Yes | QMessageBox::No) == QMessageBox::No)
            return;
    }

    CourseAssignment newA;
    newA.id = QString("assign_%1").arg(QDateTime::currentMSecsSinceEpoch());
    newA.departmentId = deptId;
    newA.year = year;
    newA.section = section;
    newA.courseCode = code;
    newA.instructorId = instId;

    if (m_db->addAssignment(newA))
    {
        showFeedback("Course and Instructor successfully mapped to section!", true);
        refreshAssignmentTable();
        refresh();
    }
    else
    {
        showFeedback("Database error adding assignment.", false);
    }
}

void AdminView::onDeleteAssignment()
{
    int row = m_assignTable->currentRow();
    if (row < 0)
    {
        showFeedback("Select a mapping to delete.", false);
        return;
    }
    QTableWidgetItem *item = m_assignTable->item(row, 0);
    if (!item)
        return;
    QString id = item->data(Qt::UserRole).toString();
    m_db->deleteAssignment(id);
    showFeedback("Mapping deleted.", true);
    refreshAssignmentTable();
    refresh();
}

// ─── Tab 3 slots ──

void AdminView::onGenerateSchedule()
{
    m_genResultLabel->hide();

    ScheduleResult res = Scheduler::generate(
        m_db->getInstructors(),
        m_db->getCourses(),
        m_db->getAssignments());

    if (res.success)
    {
        m_db->saveSchedule(res.schedule);
        m_genResultLabel->setStyleSheet(
            "background:#F0FDF4; border-left:4px solid #22C55E; padding:12px; "
            "color:#14532D; font-size:9pt; border-radius:2px;");
        m_genResultLabel->setText(
            "✅  <b>Success! Conflict-Free Timetable Formed.</b><br>"
            "The backtracking search has placed all coursework credits without collisions. "
            "Use the filters below to inspect schedules.");
        m_genResultLabel->show();

        populateViewCombos();
        m_schedulePanel->show();
        refreshScheduleGrid();
    }
    else
    {
        QString msgs;
        for (auto &e : res.errors)
            msgs += QString("<li>%1</li>").arg(e.message.toHtmlEscaped().replace("\n", "<br>"));

        m_genResultLabel->setStyleSheet(
            "background:#FEF2F2; border-left:4px solid #EF4444; padding:12px; "
            "color:#7F1D1D; font-size:9pt; border-radius:2px;");
        m_genResultLabel->setText(
            "⚠️  <b>Timetable Incompatibility Detected during CSP solving</b><br><br>"
            "Our constraint engine tried multiple backtracking depths but hit hard clashes:<br>"
            "<ul>" +
            msgs + "</ul>");
        m_genResultLabel->show();
        m_schedulePanel->hide();
    }
}

void AdminView::onExportSchedulePdf()
{
    if (m_db->getSchedule().isEmpty())
    {
        showFeedback("Generate a schedule before downloading the PDF report.", false);
        return;
    }

    QString path = QFileDialog::getSaveFileName(this, "Save PDF Report", "schedule_report.pdf", "PDF Files (*.pdf)");
    if (path.isEmpty())
        return;

    if (PdfExporter::exportAdminScheduleReport(m_db, path))
        showFeedback("PDF report saved to: " + path, true);
    else
        showFeedback("Unable to create PDF report.", false);
}

void AdminView::populateViewCombos()
{
    m_viewDeptCombo->blockSignals(true);
    m_viewDeptCombo->clear();
    for (auto &d : m_db->getDepartments())
        m_viewDeptCombo->addItem(QString("%1 (%2)").arg(d.name, d.id), d.id);
    m_viewDeptCombo->blockSignals(false);
    onViewDeptChanged(m_viewDeptCombo->currentIndex());
}

void AdminView::refreshViewYearCombo(const QString &deptId)
{
    int dur = 4;
    for (auto &d : m_db->getDepartments())
        if (d.id == deptId)
        {
            dur = d.durationYears;
            break;
        }

    m_viewYearCombo->blockSignals(true);
    m_viewYearCombo->clear();
    for (int y = 2; y <= dur; ++y)
        m_viewYearCombo->addItem(QString("Year %1").arg(y), y);
    m_viewYearCombo->blockSignals(false);
}

void AdminView::refreshViewSectionCombo(const QString &deptId, int year)
{
    QSet<QString> secs;
    QList<Department> departments = m_db->getDepartments();
    int sectionCount = 3;
    for (int index = 0; index < departments.size(); ++index)
    {
        if (departments[index].id == deptId)
        {
            sectionCount = departments[index].sectionCount;
            break;
        }
    }

    for (int index = 0; index < sectionCount && index < 5; ++index)
        secs.insert(QString("Sec %1").arg(QChar('A' + index)));

    for (auto &a : m_db->getAssignments())
        if (a.departmentId == deptId && a.year == year)
            secs.insert(a.section);

    m_viewSecCombo->blockSignals(true);
    m_viewSecCombo->clear();
    QStringList sorted = QStringList(secs.begin(), secs.end());
    sorted.sort();
    for (auto &s : sorted)
        m_viewSecCombo->addItem(s, s);
    m_viewSecCombo->blockSignals(false);
}

void AdminView::onViewDeptChanged(int /*index*/)
{
    QString deptId = m_viewDeptCombo->currentData().toString();
    if (deptId.isEmpty())
        return;

    refreshViewYearCombo(deptId);
    m_viewYearCombo->setCurrentIndex(0);

    int year = m_viewYearCombo->currentData().toInt();
    refreshViewSectionCombo(deptId, year);
    m_viewSecCombo->setCurrentIndex(0);
    refreshScheduleGrid();
}

void AdminView::onViewYearChanged(int /*index*/)
{
    QString deptId = m_viewDeptCombo->currentData().toString();
    if (deptId.isEmpty())
        return;

    int year = m_viewYearCombo->currentData().toInt();
    refreshViewSectionCombo(deptId, year);
    m_viewSecCombo->setCurrentIndex(0);
    refreshScheduleGrid();
}

void AdminView::onViewSectionChanged(int /*index*/)
{

    refreshScheduleGrid();
}

void AdminView::refreshScheduleGrid()
{
    QString deptId = m_viewDeptCombo->currentData().toString();
    int year = m_viewYearCombo->currentData().toInt();
    QString section = m_viewSecCombo->currentData().toString();

    auto schedule = m_db->getSchedule();
    auto instructors = m_db->getInstructors();

    // Clear table
    m_scheduleTable->clearContents();
    m_scheduleTable->setRowCount(9); // 8 periods + lunch row

    // Period label column
    static const QStringList periodTimes = {
        "", "8:30-9:20 AM", "9:25-10:15 AM", "10:20-11:10 AM", "11:15-12:05 PM",
        "1:30-2:20 PM", "2:25-3:15 PM", "3:20-4:10 PM", "4:15-5:05 PM"};

    // Row mapping: periods 1-4 → rows 0-3, lunch → row 4, periods 5-8 → rows 5-8
    auto periodToRow = [](int p)
    { return p <= 4 ? p - 1 : p; };

    // Set period labels
    for (int p = 1; p <= 8; ++p)
    {
        int row = periodToRow(p);
        QTableWidgetItem *lbl = new QTableWidgetItem(
            QString("Period %1\n%2").arg(p).arg(periodTimes[p]));
        lbl->setBackground(QColor("#F8FAFC"));
        lbl->setForeground(QColor("#475569"));
        lbl->setTextAlignment(Qt::AlignCenter);
        m_scheduleTable->setItem(row, 0, lbl);
    }

    // Lunch row
    QTableWidgetItem *lunch = new QTableWidgetItem("12:05 - 1:30 PM\n☕ LUNCH BREAK");
    lunch->setBackground(QColor("#F1F5F9"));
    lunch->setForeground(QColor("#475569"));
    lunch->setTextAlignment(Qt::AlignCenter);
    m_scheduleTable->setItem(4, 0, lunch);
    // Span lunch across all day columns
    for (int c = 1; c <= 5; ++c)
    {
        QTableWidgetItem *lunchCell = new QTableWidgetItem("☕  LUNCH RECESS BREAK  ☕");
        lunchCell->setBackground(QColor("#F1F5F9"));
        lunchCell->setForeground(QColor("#64748B"));
        lunchCell->setFont(QFont("Segoe UI", 8, QFont::Bold));
        lunchCell->setTextAlignment(Qt::AlignCenter);
        m_scheduleTable->setItem(4, c, lunchCell);
    }

    // Fill schedule cells
    for (auto &s : schedule)
    {
        if (s.departmentId != deptId || s.year != year || s.section != section)
            continue;

        int row = periodToRow(s.period);
        int col = s.day + 1; // day 0=Mon=col1

        QString instName;
        for (auto &i : instructors)
            if (i.id == s.instructorId)
            {
                instName = i.name;
                break;
            }

        QString cellText = QString("%1\n%2\n%3 Y%4 - %5")
                               .arg(s.courseCode, instName, s.departmentId)
                               .arg(s.year)
                               .arg(s.section);

        QTableWidgetItem *cell = new QTableWidgetItem(cellText);
        cell->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);

        if (s.isLab)
        {
            cell->setBackground(QColor("#FFFBEB"));
            cell->setForeground(QColor("#78350F"));
        }
        else
        {
            cell->setBackground(QColor("#E0F2FE"));
            cell->setForeground(QColor("#1E3A5F"));
        }
        m_scheduleTable->setItem(row, col, cell);
    }

    m_scheduleTable->resizeRowsToContents();
    m_scheduleTable->setRowHeight(4, 40); // lunch row shorter
}

void AdminView::onResetDb()
{
    if (QMessageBox::question(this, "Restore Seed Data",
                              "Are you sure you want to restore all preloaded databases? "
                              "This will wipe your current edits.") != QMessageBox::Yes)
        return;

    m_db->resetToSeeds();
    showFeedback("Database reset to safe college settings.", true);
    refresh();
}

// ─── Feedback ─────

void AdminView::showFeedback(const QString &msg, bool success)
{
    m_feedbackLabel->setStyleSheet(success
                                       ? "background:#F0FDF4; border-left:4px solid #22C55E; padding:10px; "
                                         "color:#14532D; font-size:9pt;"
                                       : "background:#FEF2F2; border-left:4px solid #EF4444; padding:10px; "
                                         "color:#7F1D1D; font-size:9pt;");
    m_feedbackLabel->setText((success ? "✅  " : "⚠️  ") + msg);
    m_feedbackLabel->setFixedHeight(44);
    m_feedbackLabel->show();
}
