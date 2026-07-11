// mainwindow.h
#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QStackedWidget>
#include <QLabel>
#include <QPushButton>
#include <QHBoxLayout>
#include <QVBoxLayout>
#include <QWidget>
#include <QStatusBar>
#include <QScrollArea>

#include "db_manager.h"
#include "loginview.h"
#include "adminview.h"
#include "instructorview.h"
#include "studentview.h"

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(DbManager *db, QWidget *parent = nullptr);
    ~MainWindow() override = default;

private slots:
    void onAdminLogin();
    void onInstructorLogin(const Instructor &inst);
    void onStudentLogin(const QString &deptId, int year, const QString &section);
    void onLogout();

private:
    void buildHeader();
    void buildStatusBar();
    void setEngineStatus(const QString &text, const QString &color = "#22c55e");

    DbManager *m_db;

    // ── Header bar ───
    QWidget *m_header = nullptr;
    QLabel *m_engineLabel = nullptr;

    // ── Page stack ──
    QStackedWidget *m_stack = nullptr;
    QScrollArea *m_pageScrollArea = nullptr;
    LoginView *m_login = nullptr;
    AdminView *m_admin = nullptr;
    InstructorView *m_instrView = nullptr;
    StudentView *m_studentView = nullptr;

    // ── Page indices ─────────
    int m_loginIdx = 0;
    int m_adminIdx = 1;
    int m_instrIdx = 2;
    int m_studentIdx = 3;
};

#endif // MAINWINDOW_H
