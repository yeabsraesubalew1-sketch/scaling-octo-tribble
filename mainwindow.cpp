// mainwindow.cpp
#include "mainwindow.h"
#include <QApplication>
#include <QFrame>

// ─── Shared stylesheet constants ──
static const QString NAVY = "#0F172A";
static const QString BLUE = "#0EA5E9";
static const QString DANGER = "#DC2626";
static const QString BGLIGHT = "#F0F9FF";

MainWindow::MainWindow(DbManager *db, QWidget *parent)
    : QMainWindow(parent), m_db(db)
{
    // ── Apply global palette ──
    setStyleSheet(QString(
                      "QMainWindow { background: %1; }"
                      "QWidget { font-family: 'Segoe UI', sans-serif; font-size: 9pt; }"
                      "QLabel  { color: #1F2937; }"
                      "QLineEdit, QComboBox, QSpinBox {"
                      "  border: 1px solid #D1D5DB;"
                      "  border-radius: 2px;"
                      "  padding: 4px 6px;"
                      "  background: white;"
                      "}"
                      "QLineEdit:focus, QComboBox:focus, QSpinBox:focus {"
                      "  border: 1px solid %2;"
                      "}"
                      "QPushButton {"
                      "  border-radius: 2px;"
                      "  padding: 5px 14px;"
                      "  font-weight: bold;"
                      "  font-size: 8pt;"
                      "  letter-spacing: 0.05em;"
                      "}"
                      "QTableWidget {"
                      "  border: 1px solid #E2E8F0;"
                      "  gridline-color: #F1F5F9;"
                      "  background: white;"
                      "  alternate-background-color: #F8FAFC;"
                      "}"
                      "QTableWidget::item { padding: 4px 6px; }"
                      "QTableWidget::item:selected { background: #E0F2FE; color: #0C4A6E; }"
                      "QHeaderView::section {"
                      "  background: #F1F5F9;"
                      "  border: none;"
                      "  border-bottom: 2px solid #CBD5E1;"
                      "  padding: 5px 6px;"
                      "  font-weight: bold;"
                      "  font-size: 8pt;"
                      "  text-transform: uppercase;"
                      "  letter-spacing: 0.05em;"
                      "  color: #475569;"
                      "}"
                      "QTabWidget::pane { border: 1px solid #E2E8F0; background: white; }"
                      "QTabBar::tab {"
                      "  background: #F8FAFC; color: #64748B;"
                      "  border: 1px solid #E2E8F0; border-bottom: none;"
                      "  padding: 8px 16px; font-weight: bold; font-size: 8pt;"
                      "  margin-right: 2px;"
                      "}"
                      "QTabBar::tab:selected { background: white; color: %3; border-top: 2px solid %2; }"
                      "QTabBar::tab:hover:!selected { background: #E0F2FE; }"
                      "QScrollBar:vertical { background: #F8FAFC; width: 8px; border-radius: 4px; }"
                      "QScrollBar::handle:vertical { background: #CBD5E1; border-radius: 4px; }"
                      "QGroupBox {"
                      "  border: 1px solid #E2E8F0; border-radius: 4px;"
                      "  margin-top: 1em; font-weight: bold; color: #374151;"
                      "}"
                      "QGroupBox::title { subcontrol-origin: margin; left: 8px; padding: 0 4px; }")
                      .arg(BGLIGHT, BLUE, NAVY));

    // ── Central widget + root layout ───────
    QWidget *central = new QWidget(this);
    setCentralWidget(central);

    QVBoxLayout *root = new QVBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ── Header ─────
    buildHeader();
    root->addWidget(m_header);

    // ── Page stack ───
    m_stack = new QStackedWidget;
    m_stack->setContentsMargins(0, 0, 0, 0);

    m_login = new LoginView(m_db, this);
    m_admin = new AdminView(m_db, this);
    m_instrView = new InstructorView(m_db, this);
    m_studentView = new StudentView(m_db, this);

    m_loginIdx = m_stack->addWidget(m_login);
    m_adminIdx = m_stack->addWidget(m_admin);
    m_instrIdx = m_stack->addWidget(m_instrView);
    m_studentIdx = m_stack->addWidget(m_studentView);

    m_pageScrollArea = new QScrollArea;
    m_pageScrollArea->setWidgetResizable(true);
    m_pageScrollArea->setFrameShape(QFrame::NoFrame);
    m_pageScrollArea->setWidget(m_stack);
    root->addWidget(m_pageScrollArea, 1);

    // ── Connect signals ───────
    connect(m_login, &LoginView::adminLoginRequested,
            this, &MainWindow::onAdminLogin);
    connect(m_login, &LoginView::instructorLoginRequested,
            this, &MainWindow::onInstructorLogin);
    connect(m_login, &LoginView::studentLoginRequested,
            this, &MainWindow::onStudentLogin);

    connect(m_admin, &AdminView::logoutRequested, this, &MainWindow::onLogout);
    connect(m_instrView, &InstructorView::logoutRequested, this, &MainWindow::onLogout);
    connect(m_studentView, &StudentView::logoutRequested, this, &MainWindow::onLogout);

    // ── Status bar ───
    buildStatusBar();

    m_stack->setCurrentIndex(m_loginIdx);
}

// ─── Header ────────

void MainWindow::buildHeader()
{
    m_header = new QWidget;
    m_header->setFixedHeight(56);
    m_header->setStyleSheet(QString(
                                "background: %1;"
                                "border-bottom: 4px solid %2;")
                                .arg(NAVY, BLUE));

    QHBoxLayout *hlay = new QHBoxLayout(m_header);
    hlay->setContentsMargins(20, 0, 20, 0);
    hlay->setSpacing(12);

    // Logo block
    QLabel *logo = new QLabel("🎓");
    logo->setStyleSheet("font-size: 18pt; color: white;");

    QLabel *title = new QLabel(
        "<b style='font-size:14pt;color:white;letter-spacing:1px;'>EduSched</b>");
    title->setTextFormat(Qt::RichText);

    hlay->addWidget(logo);
    hlay->addWidget(title);
    hlay->addStretch();

    // Engine status
    QWidget *statusBox = new QWidget;
    QVBoxLayout *sl = new QVBoxLayout(statusBox);
    sl->setContentsMargins(0, 0, 0, 0);
    sl->setSpacing(2);

    QLabel *statusLabel = new QLabel("Engine State");
    statusLabel->setStyleSheet("font-size:7pt;color:#7DD3FC;font-weight:bold;letter-spacing:1px;");

    m_engineLabel = new QLabel("● SQLite connected");
    m_engineLabel->setStyleSheet("font-size:8pt;font-family:monospace;color:#5EEAD4;font-weight:bold;");

    sl->addWidget(statusLabel, 0, Qt::AlignRight);
    sl->addWidget(m_engineLabel, 0, Qt::AlignRight);

    hlay->addWidget(statusBox);
}

void MainWindow::buildStatusBar()
{
    statusBar()->setStyleSheet(QString(
                                   "QStatusBar { background:%1; color:#7DD3FC; font-family:monospace; font-size:7pt; "
                                   "border-top:1px solid %2; }")
                                   .arg(NAVY, BLUE));
    statusBar()->showMessage(
        "DSA project 2026    |    Transaction Status: COMMITTED");
}

void MainWindow::setEngineStatus(const QString &text, const QString &color)
{
    m_engineLabel->setText("● " + text);
    m_engineLabel->setStyleSheet(
        QString("font-size:8pt;font-family:monospace;color:%1;font-weight:bold;").arg(color));
}

// ─── Routing slots ───

void MainWindow::onAdminLogin()
{
    m_admin->refresh();
    m_stack->setCurrentIndex(m_adminIdx);
    setEngineStatus("Admin session active", "#5EEAD4");
}

void MainWindow::onInstructorLogin(const Instructor &inst)
{
    m_instrView->loadInstructor(inst);
    m_stack->setCurrentIndex(m_instrIdx);
    setEngineStatus(QString("Faculty: %1").arg(inst.name), "#7DD3FC");
}

void MainWindow::onStudentLogin(const QString &deptId, int year, const QString &section)
{
    m_studentView->loadStudent(deptId, year, section);
    m_stack->setCurrentIndex(m_studentIdx);
    setEngineStatus(QString("Student: %1 Y%2 %3").arg(deptId).arg(year).arg(section), "#93C5FD");
}

void MainWindow::onLogout()
{
    m_stack->setCurrentIndex(m_loginIdx);
    m_login->reset();
    setEngineStatus("SQLite connected", "#5EEAD4");
}
