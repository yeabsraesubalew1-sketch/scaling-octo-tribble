// studentview.cpp
#include "studentview.h"
#include "pdf_exporter.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QListWidgetItem>
#include <QGroupBox>
#include <QFrame>
#include <QScrollArea>
#include <QPushButton>
#include <QFileDialog>
#include <QMessageBox>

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

StudentView::StudentView(DbManager *db, QWidget *parent)
    : QWidget(parent), m_db(db)
{
    buildUi();
}

void StudentView::buildUi()
{
    applyReadableControlStyle(this);

    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ── Header band ──
    QWidget *header = new QWidget;
    header->setStyleSheet(QString(
                              "background:%1; border-bottom:4px solid %2;")
                              .arg(NAVY, BLUE));
    header->setFixedHeight(72);

    QHBoxLayout *hl = new QHBoxLayout(header);
    hl->setContentsMargins(20, 0, 20, 0);

    QLabel *icon = new QLabel("🎓");
    icon->setStyleSheet("font-size:18pt; color:white;");

    QWidget *titleBlock = new QWidget;
    QVBoxLayout *tbl = new QVBoxLayout(titleBlock);
    tbl->setContentsMargins(0, 0, 0, 0);
    tbl->setSpacing(2);

    m_headerLabel = new QLabel("Student Matrix");
    m_headerLabel->setStyleSheet(
        "font-size:11pt; font-weight:bold; color:white;");

    QLabel *subLabel = new QLabel("5-DAY SECTION TIMETABLE");
    subLabel->setStyleSheet(
        "font-size:7pt; color:#7DD3FC; font-family:monospace; letter-spacing:2px;");

    tbl->addWidget(m_headerLabel);
    tbl->addWidget(subLabel);

    hl->addWidget(icon);
    hl->addWidget(titleBlock);
    hl->addStretch();

    QPushButton *logoutBtn = new QPushButton("Exit Timetable");
    logoutBtn->setStyleSheet(QString(
                                 "QPushButton { background:%1; color:white; border:none; padding:7px 14px; "
                                 "font-weight:bold; font-size:8pt; text-transform:uppercase; border-radius:2px; }"
                                 "QPushButton:hover { background:#C53030; }")
                                 .arg(DANGER));
    connect(logoutBtn, &QPushButton::clicked, this, &StudentView::logoutRequested);
    hl->addWidget(logoutBtn);

    QPushButton *downloadBtn = new QPushButton("Download PDF");
    downloadBtn->setStyleSheet(QString(
        "QPushButton { background:#0F766E; color:white; border:none; padding:7px 14px; "
        "font-weight:bold; font-size:8pt; text-transform:uppercase; border-radius:2px; }"
        "QPushButton:hover { background:#115E59; }"));
    connect(downloadBtn, &QPushButton::clicked, this, &StudentView::downloadPdfReport);
    hl->addWidget(downloadBtn);

    root->addWidget(header);

    // ── Empty state ──
    m_emptyLabel = new QLabel(
        "📚  Timetable Has Not Been Formed\n\n"
        "The Dean has not computed the final matrix scheduler yet.\n"
        "Please contact your Registrar to initiate schedule solving!");
    m_emptyLabel->setAlignment(Qt::AlignCenter);
    m_emptyLabel->setStyleSheet(
        "color:#64748B; font-size:10pt; padding:60px; "
        "border:2px dashed #CBD5E1; margin:20px; border-radius:4px;");
    m_emptyLabel->setWordWrap(true);

    // ── Main content ──────────
    m_contentWidget = new QWidget;
    QHBoxLayout *cl = new QHBoxLayout(m_contentWidget);
    cl->setContentsMargins(16, 16, 16, 16);
    cl->setSpacing(16);

    // Left panel — course directory
    QGroupBox *courseBox = new QGroupBox("Classroom Directory");
    courseBox->setFixedWidth(280);
    QVBoxLayout *cvl = new QVBoxLayout(courseBox);

    m_courseList = new QListWidget;
    m_courseList->setStyleSheet(
        "QListWidget { border:1px solid #E2E8F0; border-radius:2px; }"
        "QListWidget::item { padding:8px; border-bottom:1px solid #F1F5F9; }"
        "QListWidget::item:hover { background:#F8FAFC; }");
    cvl->addWidget(m_courseList);

    // Time info box
    QLabel *timeInfo = new QLabel(
        "<b style='color:#9CA3AF;font-size:7pt;'>TIME ALLOCATIONS</b><br>"
        "Lessons start at 8:30 AM. Each slot is exactly 50 minutes long "
        "with a 5-minute transition period. Lab blocks are kept contiguous.");
    timeInfo->setStyleSheet(
        "background:#F9FAFB; border:1px solid #E5E7EB; "
        "padding:8px; font-size:8pt; color:#374151; border-radius:2px;");
    timeInfo->setTextFormat(Qt::RichText);
    timeInfo->setWordWrap(true);
    cvl->addWidget(timeInfo);

    cl->addWidget(courseBox);

    // Right panel — timetable grid
    QWidget *tablePanel = new QWidget;
    QVBoxLayout *tpl = new QVBoxLayout(tablePanel);
    tpl->setContentsMargins(0, 0, 0, 0);
    tpl->setSpacing(8);

    QLabel *tableTitle = new QLabel("5-Day Section Timetable Grid");
    tableTitle->setStyleSheet(
        "font-size:11pt; font-weight:bold; color:#1E293B;");
    tpl->addWidget(tableTitle);

    // 9 rows: 4 morning periods + lunch + 4 afternoon periods
    m_schedTable = new QTableWidget(9, 6);
    m_schedTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_schedTable->verticalHeader()->setVisible(false);
    m_schedTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_schedTable->setHorizontalHeaderLabels(
        {"Time Slots", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday"});
    m_schedTable->setAlternatingRowColors(false);
    m_schedTable->verticalHeader()->setDefaultSectionSize(58);
    tpl->addWidget(m_schedTable, 1);

    cl->addWidget(tablePanel, 1);

    // ── Scroll wrapper ────────
    QScrollArea *scroll = new QScrollArea;
    scroll->setWidget(m_contentWidget);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);

    root->addWidget(m_emptyLabel);
    root->addWidget(scroll, 1);

    m_emptyLabel->hide();
    m_contentWidget->hide();
}

// ─── loadStudent ───

void StudentView::loadStudent(const QString &deptId, int year, const QString &section)
{
    m_deptId = deptId;
    m_year = year;
    m_section = section;

    m_headerLabel->setText(
        QString("Student Matrix: Year %1  Section %2  —  Dept %3")
            .arg(year)
            .arg(section)
            .arg(deptId));

    auto schedule = m_db->getSchedule();

    if (schedule.isEmpty())
    {
        m_emptyLabel->show();
        m_contentWidget->hide();
        return;
    }

    m_emptyLabel->hide();
    m_contentWidget->show();

    refreshCourseList();
    refreshTimetable();
}

// ─── refreshCourseList ────────

void StudentView::refreshCourseList()
{
    auto assignments = m_db->getAssignments();
    auto courses = m_db->getCourses();
    auto instructors = m_db->getInstructors();

    m_courseList->clear();

    for (auto &a : assignments)
    {
        if (a.departmentId != m_deptId ||
            a.year != m_year ||
            a.section != m_section)
            continue;

        Course c;
        for (auto &cr : courses)
            if (cr.code == a.courseCode)
            {
                c = cr;
                break;
            }

        QString instName = "Faculty staff";
        for (auto &i : instructors)
            if (i.id == a.instructorId)
            {
                instName = i.name;
                break;
            }

        QString text = QString("%1\n%2\nFac: %3")
                           .arg(a.courseCode, c.title.isEmpty() ? "Course" : c.title, instName);

        if (c.hasLab)
            text += "  [Lab Included]";

        QListWidgetItem *item = new QListWidgetItem(text);
        item->setForeground(QColor("#1E293B"));
        m_courseList->addItem(item);
    }

    if (m_courseList->count() == 0)
    {
        QListWidgetItem *item = new QListWidgetItem("No courses linked to your section.");
        item->setForeground(QColor("#94A3B8"));
        m_courseList->addItem(item);
    }
}

// ─── refreshTimetable ────────

void StudentView::refreshTimetable()
{
    auto schedule = m_db->getSchedule();
    auto instructors = m_db->getInstructors();

    m_schedTable->clearContents();

    // Row mapping: periods 1-4 → rows 0-3, lunch → row 4, periods 5-8 → rows 5-8
    auto periodToRow = [](int p) -> int
    { return p <= 4 ? p - 1 : p; };

    static const QStringList periodTimes = {
        "",
        "8:30-9:20 AM",
        "9:25-10:15 AM",
        "10:20-11:10 AM",
        "11:15-12:05 PM",
        "1:30-2:20 PM",
        "2:25-3:15 PM",
        "3:20-4:10 PM",
        "4:15-5:05 PM"};

    // ── Period label column ───
    for (int p = 1; p <= 8; ++p)
    {
        int row = periodToRow(p);
        QTableWidgetItem *lbl = new QTableWidgetItem(
            QString("Period %1\n%2").arg(p).arg(periodTimes[p]));
        lbl->setBackground(QColor("#F8FAFC"));
        lbl->setForeground(QColor("#475569"));
        lbl->setFont(QFont("Segoe UI", 8, QFont::Bold));
        lbl->setTextAlignment(Qt::AlignCenter);
        m_schedTable->setItem(row, 0, lbl);
    }

    // ── Lunch row ──
    QTableWidgetItem *lunchTime = new QTableWidgetItem("12:05-1:30 PM");
    lunchTime->setBackground(QColor("#F1F5F9"));
    lunchTime->setForeground(QColor("#475569"));
    lunchTime->setFont(QFont("Segoe UI", 8, QFont::Bold));
    lunchTime->setTextAlignment(Qt::AlignCenter);
    m_schedTable->setItem(4, 0, lunchTime);

    for (int c = 1; c <= 5; ++c)
    {
        QTableWidgetItem *lc = new QTableWidgetItem("☕  LUNCH RECESS BREAK  ☕");
        lc->setBackground(QColor("#F1F5F9"));
        lc->setForeground(QColor("#64748B"));
        lc->setFont(QFont("Segoe UI", 8, QFont::Bold));
        lc->setTextAlignment(Qt::AlignCenter);
        m_schedTable->setItem(4, c, lc);
    }
    m_schedTable->setRowHeight(4, 36);

    // ── Empty slots ──
    for (int p = 1; p <= 8; ++p)
    {
        int row = periodToRow(p);
        for (int c = 1; c <= 5; ++c)
        {
            if (!m_schedTable->item(row, c))
            {
                QTableWidgetItem *empty = new QTableWidgetItem("[ open ]");
                empty->setForeground(QColor("#CBD5E1"));
                empty->setTextAlignment(Qt::AlignCenter);
                empty->setFont(QFont("Segoe UI", 8, QFont::StyleItalic));
                m_schedTable->setItem(row, c, empty);
            }
        }
    }

    // ── Scheduled classes ─────
    for (auto &s : schedule)
    {
        if (s.departmentId != m_deptId ||
            s.year != m_year ||
            s.section != m_section)
            continue;

        int row = periodToRow(s.period);
        int col = s.day + 1; // day 0=Mon → col 1

        QString instName;
        for (auto &i : instructors)
            if (i.id == s.instructorId)
            {
                instName = i.name;
                break;
            }
        if (instName.isEmpty())
            instName = "Dr. Faculty";

        QString cellText = s.courseCode + "\n" + instName;
        if (s.isLab)
            cellText += "\n[LAB]";

        QTableWidgetItem *cell = new QTableWidgetItem(cellText);
        cell->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        cell->setFont(QFont("Segoe UI", 8));

        if (s.isLab)
        {
            // Amber / lab style
            cell->setBackground(QColor("#FFFBEB"));
            cell->setForeground(QColor("#78350F"));
        }
        else
        {
            // Blue / lecture style
            cell->setBackground(QColor("#E0F2FE"));
            cell->setForeground(QColor("#1E3A5F"));
        }

        m_schedTable->setItem(row, col, cell);
    }

    m_schedTable->resizeRowsToContents();
    m_schedTable->setRowHeight(4, 36); // keep lunch row compact
}

void StudentView::downloadPdfReport()
{
    if (m_deptId.isEmpty() || m_section.isEmpty())
        return;

    QString path = QFileDialog::getSaveFileName(this, "Save Student Timetable", "student_timetable.pdf",
                                                "PDF Files (*.pdf)");
    if (path.isEmpty())
        return;

    if (PdfExporter::exportStudentTimetableReport(m_db, path, m_deptId, m_year, m_section))
        QMessageBox::information(this, "PDF Export", "Student timetable PDF saved successfully.");
    else
        QMessageBox::warning(this, "PDF Export", "Unable to create the student timetable PDF.");
}
