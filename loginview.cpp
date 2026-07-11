// loginview.cpp
#include "loginview.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QGroupBox>
#include <QFrame>
#include <QScrollArea>
#include <QKeyEvent>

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

LoginView::LoginView(DbManager *db, QWidget *parent)
    : QWidget(parent), m_db(db)
{
    buildUi();
}

void LoginView::buildUi()
{
    applyReadableControlStyle(this);

    // ── Outer scroll area so it works on small screens ────
    QVBoxLayout *outerLayout = new QVBoxLayout(this);
    outerLayout->setAlignment(Qt::AlignCenter);
    outerLayout->setContentsMargins(20, 30, 20, 30);

    // ── Card container ────────
    QFrame *card = new QFrame;
    card->setFixedWidth(420);
    card->setStyleSheet(
        "QFrame {"
        "  background: white;"
        "  border: 2px solid #E2E8F0;"
        "  border-radius: 4px;"
        "}");

    QVBoxLayout *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(0, 0, 0, 0);
    cardLayout->setSpacing(0);

    // ── Header band ──
    QWidget *headerBand = new QWidget;
    headerBand->setStyleSheet(QString(
                                  "background: %1; border-bottom: 4px solid %2; border-radius: 2px 2px 0 0;")
                                  .arg(NAVY, BLUE));
    headerBand->setFixedHeight(110);

    QVBoxLayout *hbLayout = new QVBoxLayout(headerBand);
    hbLayout->setAlignment(Qt::AlignCenter);
    hbLayout->setSpacing(4);

    QLabel *logoLbl = new QLabel("🎓");
    logoLbl->setStyleSheet("font-size: 22pt; color: white;");
    logoLbl->setAlignment(Qt::AlignCenter);

    QLabel *titleLbl = new QLabel(
        "<center><b style='font-size:13pt;color:white;'>EduSched</b><br>"
        "<span style='font-size:7pt;color:#7DD3FC;letter-spacing:2px;font-family:monospace;'>"
        "sCHEDULE CONFLICT SOLVER</span></center>");
    titleLbl->setTextFormat(Qt::RichText);

    hbLayout->addWidget(logoLbl);
    hbLayout->addWidget(titleLbl);
    cardLayout->addWidget(headerBand);

    // ── Form body ──
    QWidget *body = new QWidget;
    body->setStyleSheet("background: white;");
    QVBoxLayout *bodyLayout = new QVBoxLayout(body);
    bodyLayout->setContentsMargins(28, 20, 28, 28);
    bodyLayout->setSpacing(16);

    // Role selector
    QLabel *roleLbl = new QLabel("SELECT FACULTY PORTAL");
    roleLbl->setStyleSheet("font-size:7pt;font-weight:bold;color:#9CA3AF;letter-spacing:1px;");

    QWidget *roleRow = new QWidget;
    QHBoxLayout *rlay = new QHBoxLayout(roleRow);
    rlay->setContentsMargins(0, 0, 0, 0);
    rlay->setSpacing(6);

    m_rbStudent = new QRadioButton("Student");
    m_rbInstr = new QRadioButton("Instructor");
    m_rbAdmin = new QRadioButton("Registrar");
    m_rbStudent->setChecked(true);

    QString rbStyle = QString(
                          "QRadioButton {"
                          "  padding: 8px 10px;"
                          "  border: 1px solid #94A3B8;"
                          "  border-radius: 3px;"
                          "  font-size: 9pt;"
                          "  font-weight: bold;"
                          "  color: #111827;"
                          "  background: white;"
                          "  min-height: 22px;"
                          "}"
                          "QRadioButton:hover { background: #F8FAFC; border: 1px solid #64748B; }"
                          "QRadioButton:checked { background:#E0F2FE; border: 2px solid %1; color: %2; }"
                          "QRadioButton::indicator { width: 12px; height: 12px; border-radius: 6px; border: 1px solid #94A3B8; background: white; margin-right: 6px; }"
                          "QRadioButton::indicator:hover { border: 1px solid #64748B; }"
                          "QRadioButton::indicator:checked { background: %1; border: 1px solid %1; }")
                          .arg(BLUE, NAVY);
    m_rbStudent->setStyleSheet(rbStyle);
    m_rbInstr->setStyleSheet(rbStyle);
    m_rbAdmin->setStyleSheet(rbStyle);
    m_rbStudent->installEventFilter(this);
    m_rbInstr->installEventFilter(this);
    m_rbAdmin->installEventFilter(this);

    m_roleGroup = new QButtonGroup(this);
    m_roleGroup->addButton(m_rbStudent, 0);
    m_roleGroup->addButton(m_rbInstr, 1);
    m_roleGroup->addButton(m_rbAdmin, 2);

    rlay->addWidget(m_rbStudent, 1);
    rlay->addWidget(m_rbInstr, 1);
    rlay->addWidget(m_rbAdmin, 1);

    // Error label
    m_errorLabel = new QLabel;
    m_errorLabel->setStyleSheet(
        "background:#FEF2F2; border-left:4px solid #EF4444; padding:8px; "
        "color:#991B1B; font-size:8pt; border-radius:2px;");
    m_errorLabel->setWordWrap(true);
    m_errorLabel->hide();

    // ── Stacked form pages ────
    m_formStack = new QStackedWidget;

    // Page 0: Student form
    QWidget *studentPage = new QWidget;
    QFormLayout *sf = new QFormLayout(studentPage);
    sf->setLabelAlignment(Qt::AlignLeft);
    sf->setSpacing(10);
    sf->setContentsMargins(0, 0, 0, 0);

    m_deptCombo = new QComboBox;
    m_yearCombo = new QComboBox;
    m_sectionCombo = new QComboBox;
    m_deptCombo->installEventFilter(this);
    m_yearCombo->installEventFilter(this);
    m_sectionCombo->installEventFilter(this);
    populateDeptCombo();

    sf->addRow("Department:", m_deptCombo);
    sf->addRow("Year Level:", m_yearCombo);
    sf->addRow("Section:", m_sectionCombo);

    // Page 1&2: Credentials form (shared by admin + instructor)
    QWidget *credPage = new QWidget;
    QFormLayout *cf = new QFormLayout(credPage);
    cf->setLabelAlignment(Qt::AlignLeft);
    cf->setSpacing(10);
    cf->setContentsMargins(0, 0, 0, 0);

    m_usernameEdit = new QLineEdit;
    m_usernameEdit->setPlaceholderText("e.g. admin");
    m_passwordEdit = new QLineEdit;
    m_passwordEdit->setPlaceholderText("••••••••");
    m_passwordEdit->setEchoMode(QLineEdit::Password);
    m_usernameEdit->installEventFilter(this);
    m_passwordEdit->installEventFilter(this);

    // Hint label
    m_hintLabel = new QLabel;
    m_hintLabel->setStyleSheet("background:#F9FAFB; border:1px solid #E5E7EB; padding:8px; "
                               "font-size:8pt; border-radius:2px; color:#374151;");
    m_hintLabel->setWordWrap(true);
    m_hintLabel->setTextFormat(Qt::RichText);

    cf->addRow("Username:", m_usernameEdit);
    cf->addRow("Password:", m_passwordEdit);
    cf->addRow("", m_hintLabel);

    m_formStack->addWidget(studentPage); // index 0
    m_formStack->addWidget(credPage);    // index 1 (instructor + admin share same page)

    // Login button
    m_loginBtn = new QPushButton("Verify & Map Timetable");
    m_loginBtn->setStyleSheet(QString(
                                  "QPushButton { background:%1; color:white; border:none; padding:9px; "
                                  "font-weight:bold; font-size:8pt; text-transform:uppercase; letter-spacing:1px; }"
                                  "QPushButton:hover { background:#0284C7; }")
                                  .arg(BLUE));
    m_loginBtn->setFixedHeight(36);
    m_loginBtn->installEventFilter(this);

    bodyLayout->addWidget(roleLbl);
    bodyLayout->addWidget(roleRow);
    bodyLayout->addWidget(m_errorLabel);
    bodyLayout->addWidget(m_formStack);
    bodyLayout->addWidget(m_loginBtn);

    cardLayout->addWidget(body);
    outerLayout->addWidget(card, 0, Qt::AlignCenter);

    // ── Connections ───
    connect(m_roleGroup, QOverload<int>::of(&QButtonGroup::idClicked),
            this, &LoginView::onRoleChanged);
    connect(m_loginBtn, &QPushButton::clicked,
            this, &LoginView::onLoginClicked);
    connect(m_deptCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &LoginView::onDeptChanged);

    onRoleChanged(0); // init to student page
}

// ─── Populate combos ──────────

void LoginView::populateDeptCombo()
{
    m_deptCombo->clear();
    QList<Department> depts = m_db->getDepartments();
    for (auto &d : depts)
        m_deptCombo->addItem(QString("%1 (%2) - %3 Yrs").arg(d.name, d.id).arg(d.durationYears), d.id);
    onDeptChanged(0);
}

void LoginView::onDeptChanged(int index)
{
    if (index < 0)
        return;
    QString deptId = m_deptCombo->itemData(index).toString();

    // Find durationYears for this dept
    int dur = 4;
    for (auto &d : m_db->getDepartments())
        if (d.id == deptId)
        {
            dur = d.durationYears;
            break;
        }

    m_yearCombo->clear();
    for (int y = 2; y <= dur; ++y)
        m_yearCombo->addItem(QString("Year %1").arg(y), y);

    populateSectionCombo();
}

void LoginView::populateSectionCombo()
{
    m_sectionCombo->clear();
    QString deptId = m_deptCombo->currentData().toString();
    int year = m_yearCombo->currentData().toInt();

    int sectionCount = 3;
    QList<Department> depts = m_db->getDepartments();
    for (int index = 0; index < depts.size(); ++index)
    {
        if (depts[index].id == deptId)
        {
            sectionCount = depts[index].sectionCount;
            break;
        }
    }

    QSet<QString> secs;
    for (int index = 0; index < sectionCount && index < 5; ++index)
        secs.insert(QString("Sec %1").arg(QChar('A' + index)));

    for (auto &a : m_db->getAssignments())
        if (a.departmentId == deptId && a.year == year)
            secs.insert(a.section);

    QStringList sorted = QStringList(secs.begin(), secs.end());
    sorted.sort();
    for (auto &s : sorted)
        m_sectionCombo->addItem(s, s);
}

// ─── Role change ───

void LoginView::onRoleChanged(int id)
{
    m_errorLabel->hide();
    if (id == 0)
    {
        // Student
        m_formStack->setCurrentIndex(0);
        m_loginBtn->setText("View Timetable");
        m_hintLabel->hide();
        populateDeptCombo();
    }
    else
    {
        // Instructor or Admin
        m_formStack->setCurrentIndex(1);
        m_usernameEdit->clear();
        m_passwordEdit->clear();
        m_usernameEdit->setPlaceholderText(id == 2 ? "e.g. admin" : "e.g. abebe");
        m_loginBtn->setText(id == 2 ? "Log in as admin" : "Log in as instructor");
        updateCredentialHint(id);
        m_hintLabel->show();
    }
}

void LoginView::updateCredentialHint(int roleId)
{
    if (roleId == 2)
    {
        m_hintLabel->setText(
            "<span style='color:#9CA3AF;font-size:7pt;font-weight:bold;'>SEED CREDENTIALS</span><br>"
            "Admin → <b>admin</b> / <b>admin123</b>");
    }
    else if (roleId == 1)
    {
        m_hintLabel->setText(
            "<span style='color:#9CA3AF;font-size:7pt;font-weight:bold;'>SEED CREDENTIALS</span><br>"
            "Instructor → <b>abebe</b>, <b>betty</b>, or <b>dawit</b> / <b>123</b>");
    }
}

// ─── Login handler ───

void LoginView::onLoginClicked()
{
    m_errorLabel->hide();
    int role = m_roleGroup->checkedId();

    if (role == 0)
    {
        // Student
        QString deptId = m_deptCombo->currentData().toString();
        int year = m_yearCombo->currentData().toInt();
        QString section = m_sectionCombo->currentData().toString();

        if (deptId.isEmpty())
        {
            showError("Please select a department first.");
            return;
        }
        emit studentLoginRequested(deptId, year, section);
    }
    else if (role == 2)
    {
        // Admin
        QString u = m_usernameEdit->text().trimmed();
        QString p = m_passwordEdit->text();
        if (!m_db->checkAdminCredentials(u, p))
        {
            showError("Invalid Administrator credentials.");
            return;
        }
        emit adminLoginRequested();
    }
    else
    {
        // Instructor
        QString u = m_usernameEdit->text().trimmed();
        QString p = m_passwordEdit->text();
        Instructor inst = m_db->findInstructor(u, p);
        if (inst.id.isEmpty())
        {
            showError("Invalid Instructor username or password.");
            return;
        }
        emit instructorLoginRequested(inst);
    }
}

bool LoginView::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::KeyPress)
    {
        QKeyEvent *keyEvent = static_cast<QKeyEvent *>(event);
        if (keyEvent->key() == Qt::Key_Return || keyEvent->key() == Qt::Key_Enter)
        {
            if (watched == m_usernameEdit || watched == m_passwordEdit ||
                watched == m_deptCombo || watched == m_yearCombo || watched == m_sectionCombo ||
                watched == m_rbStudent || watched == m_rbInstr || watched == m_rbAdmin ||
                watched == m_loginBtn)
            {
                onLoginClicked();
                return true;
            }
        }
    }

    return QWidget::eventFilter(watched, event);
}

void LoginView::showError(const QString &msg)
{
    m_errorLabel->setText(msg);
    m_errorLabel->show();
}

void LoginView::reset()
{
    m_errorLabel->hide();
    m_rbStudent->setChecked(true);
    onRoleChanged(0);
    m_usernameEdit->clear();
    m_passwordEdit->clear();
    populateDeptCombo();
}
