// instructorview.cpp
#include "instructorview.h"
#include "pdf_exporter.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QListWidgetItem>
#include <QFrame>
#include <QGroupBox>
#include <QScrollArea>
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

InstructorView::InstructorView(DbManager *db, QWidget *parent)
    : QWidget(parent), m_db(db)
{
    buildUi();
}

void InstructorView::buildUi()
{
    applyReadableControlStyle(this);

    QVBoxLayout *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ── Header band ──
    QWidget *header = new QWidget;
    header->setStyleSheet(QString("background:%1; border-bottom:4px solid %2;").arg(NAVY, BLUE));
    header->setFixedHeight(72);

    QHBoxLayout *hl = new QHBoxLayout(header);
    hl->setContentsMargins(20, 0, 20, 0);

    QLabel *icon = new QLabel("🎓");
    icon->setStyleSheet("font-size:18pt; color:white;");

    QWidget *titleBlock = new QWidget;
    QVBoxLayout *tbl = new QVBoxLayout(titleBlock);
    tbl->setContentsMargins(0, 0, 0, 0);
    tbl->setSpacing(2);

    m_nameLabel = new QLabel("Welcome, Faculty");
    m_nameLabel->setStyleSheet("font-size:11pt; font-weight:bold; color:white;");

    m_loadLabel = new QLabel("Academic Faculty Portal");
    m_loadLabel->setStyleSheet("font-size:8pt; color:#7DD3FC; font-family:monospace;");

    tbl->addWidget(m_nameLabel);
    tbl->addWidget(m_loadLabel);

    hl->addWidget(icon);
    hl->addWidget(titleBlock);
    hl->addStretch();

    QPushButton *logoutBtn = new QPushButton("Exit Faculty Dashboard");
    logoutBtn->setStyleSheet(QString(
                                 "QPushButton { background:%1; color:white; border:none; padding:7px 14px; "
                                 "font-weight:bold; font-size:8pt; text-transform:uppercase; border-radius:2px; }"
                                 "QPushButton:hover { background:#C53030; }")
                                 .arg(DANGER));
    connect(logoutBtn, &QPushButton::clicked, this, &InstructorView::logoutRequested);
    hl->addWidget(logoutBtn);

    QPushButton *downloadBtn = new QPushButton("Download PDF");
    downloadBtn->setStyleSheet(QString(
        "QPushButton { background:#0F766E; color:white; border:none; padding:7px 14px; "
        "font-weight:bold; font-size:8pt; text-transform:uppercase; border-radius:2px; }"
        "QPushButton:hover { background:#115E59; }"));
    connect(downloadBtn, &QPushButton::clicked, this, &InstructorView::downloadPdfReport);
    hl->addWidget(downloadBtn);

    root->addWidget(header);

    // ── Empty state (shown if no schedule generated) ────
    m_emptyLabel = new QLabel(
        "📚  Academic Timetable Not Formed\n\n"
        "The Department Registrar has not completed schedule generation yet.\n"
        "Please request your Registrar to run the Backtracking Solver.");
    m_emptyLabel->setAlignment(Qt::AlignCenter);
    m_emptyLabel->setStyleSheet(
        "color:#64748B; font-size:10pt; padding:60px; "
        "border:2px dashed #CBD5E1; margin:20px; border-radius:4px;");
    m_emptyLabel->setWordWrap(true);

    // ── Content area ──────────
    m_contentWidget = new QWidget;
    QHBoxLayout *cl = new QHBoxLayout(m_contentWidget);
    cl->setContentsMargins(16, 16, 16, 16);
    cl->setSpacing(16);

    // Left panel — workload
    QGroupBox *workloadBox = new QGroupBox("My Lecturing Workload");
    workloadBox->setFixedWidth(280);
    QVBoxLayout *wl = new QVBoxLayout(workloadBox);

    m_workloadList = new QListWidget;
    m_workloadList->setStyleSheet(
        "QListWidget { border:1px solid #E2E8F0; border-radius:2px; }"
        "QListWidget::item { padding:8px; border-bottom:1px solid #F1F5F9; }"
        "QListWidget::item:hover { background:#F8FAFC; }");
    wl->addWidget(m_workloadList);

    cl->addWidget(workloadBox);

    // Right panel — timetable
    QWidget *tablePanel = new QWidget;
    QVBoxLayout *tpl = new QVBoxLayout(tablePanel);
    tpl->setContentsMargins(0, 0, 0, 0);
    tpl->setSpacing(8);

    QLabel *tableTitle = new QLabel("My Personalized 5-Day Lecture Matrix");
    tableTitle->setStyleSheet("font-size:11pt;font-weight:bold;color:#1E293B;");
    tpl->addWidget(tableTitle);

    m_schedTable = new QTableWidget(9, 6);
    m_schedTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_schedTable->verticalHeader()->setVisible(false);
    m_schedTable->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_schedTable->setHorizontalHeaderLabels(
        {"Period & Hour", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday"});
    m_schedTable->setAlternatingRowColors(false);
    m_schedTable->verticalHeader()->setDefaultSectionSize(56);
    tpl->addWidget(m_schedTable, 1);

    cl->addWidget(tablePanel, 1);

    // ── Assemble ───
    QScrollArea *scrollArea = new QScrollArea;
    scrollArea->setWidget(m_contentWidget);
    scrollArea->setWidgetResizable(true);
    scrollArea->setFrameShape(QFrame::NoFrame);

    root->addWidget(m_emptyLabel);
    root->addWidget(scrollArea, 1);

    m_emptyLabel->hide();
    m_contentWidget->hide();
}

// ─── loadInstructor ──

void InstructorView::loadInstructor(const Instructor &inst)
{
    m_instructor = inst;

    auto schedule = m_db->getSchedule();
    auto assignments = m_db->getAssignments();

    if (schedule.isEmpty())
    {
        m_emptyLabel->show();
        m_contentWidget->hide();
        m_nameLabel->setText(QString("Welcome, %1").arg(inst.name));
        m_loadLabel->setText("ACADEMIC FACULTY PORTAL — Schedule not yet generated");
        return;
    }

    m_emptyLabel->hide();
    m_contentWidget->show();

    m_nameLabel->setText(QString("Welcome, %1").arg(inst.name));
    refreshWorkload();
    refreshTimetable();
}

// ─── refreshWorkload ─────────

void InstructorView::refreshWorkload()
{
    auto assignments = m_db->getAssignments();
    auto courses = m_db->getCourses();

    m_workloadList->clear();
    int totalH = 0;

    for (auto &a : assignments)
    {
        if (a.instructorId != m_instructor.id)
            continue;

        Course c;
        for (auto &cr : courses)
            if (cr.code == a.courseCode)
            {
                c = cr;
                break;
            }
        int hrs = c.lectureHours + (c.hasLab ? c.labHours : 0);
        totalH += hrs;

        QString text = QString("%1 — %2 hrs\n%3\n%4 Y%5 %6")
                           .arg(a.courseCode)
                           .arg(hrs)
                           .arg(c.title, a.departmentId)
                           .arg(a.year)
                           .arg(a.section);

        QListWidgetItem *item = new QListWidgetItem(text);
        item->setForeground(QColor("#1E293B"));
        m_workloadList->addItem(item);
    }

    m_loadLabel->setText(
        QString("ACADEMIC FACULTY PORTAL — Workload: %1/%2 Hours")
            .arg(totalH)
            .arg(m_instructor.maxHoursPerWeek));
}

// ─── refreshTimetable ────────

void InstructorView::refreshTimetable()
{
    auto schedule = m_db->getSchedule();

    m_schedTable->clearContents();

    auto periodToRow = [](int p)
    { return p <= 4 ? p - 1 : p; };

    static const QStringList periodTimes = {
        "", "8:30-9:20 AM", "9:25-10:15 AM", "10:20-11:10 AM", "11:15-12:05 PM",
        "1:30-2:20 PM", "2:25-3:15 PM", "3:20-4:10 PM", "4:15-5:05 PM"};

    // Period labels
    for (int p = 1; p <= 8; ++p)
    {
        int row = periodToRow(p);
        QTableWidgetItem *lbl = new QTableWidgetItem(
            QString("Period %1\n%2").arg(p).arg(periodTimes[p]));
        lbl->setBackground(QColor("#F8FAFC"));
        lbl->setForeground(QColor("#475569"));
        lbl->setTextAlignment(Qt::AlignCenter);
        m_schedTable->setItem(row, 0, lbl);
    }

    // Lunch row
    QTableWidgetItem *lunchLbl = new QTableWidgetItem("12:05-1:30 PM");
    lunchLbl->setBackground(QColor("#F1F5F9"));
    lunchLbl->setTextAlignment(Qt::AlignCenter);
    m_schedTable->setItem(4, 0, lunchLbl);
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

    // Schedule cells for this instructor
    for (auto &s : schedule)
    {
        if (s.instructorId != m_instructor.id)
            continue;

        int row = periodToRow(s.period);
        int col = s.day + 1;

        QString cellText = QString("%1\n%2 Y%3\n%4")
                               .arg(s.courseCode, s.departmentId)
                               .arg(s.year)
                               .arg(s.section);

        if (s.isLab)
            cellText += "\n[LAB]";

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
        m_schedTable->setItem(row, col, cell);
    }

    m_schedTable->resizeRowsToContents();
    m_schedTable->setRowHeight(4, 36);
}

void InstructorView::downloadPdfReport()
{
    if (m_instructor.id.isEmpty())
        return;

    QString path = QFileDialog::getSaveFileName(this, "Save Instructor Timetable", "instructor_timetable.pdf",
                                                "PDF Files (*.pdf)");
    if (path.isEmpty())
        return;

    if (PdfExporter::exportInstructorTimetableReport(m_db, path, m_instructor.id))
        QMessageBox::information(this, "PDF Export", "Instructor timetable PDF saved successfully.");
    else
        QMessageBox::warning(this, "PDF Export", "Unable to create the instructor timetable PDF.");
}
