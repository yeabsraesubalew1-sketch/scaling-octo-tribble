// instructorview.h
#ifndef INSTRUCTORVIEW_H
#define INSTRUCTORVIEW_H

#include <QWidget>
#include <QLabel>
#include <QTableWidget>
#include <QListWidget>
#include <QPushButton>
#include <QStackedWidget>
#include <QGroupBox>
#include <QScrollArea>
#include <QFrame>
#include "db_manager.h"

class InstructorView : public QWidget
{
    Q_OBJECT

public:
    explicit InstructorView(DbManager *db, QWidget *parent = nullptr);
    void loadInstructor(const Instructor &inst);
    void downloadPdfReport();

signals:
    void logoutRequested();

private:
    void buildUi();
    void refreshTimetable();
    void refreshWorkload();

    DbManager *m_db;
    Instructor m_instructor;

    QLabel *m_nameLabel = nullptr;
    QLabel *m_loadLabel = nullptr;
    QListWidget *m_workloadList = nullptr;
    QTableWidget *m_schedTable = nullptr;
    QLabel *m_emptyLabel = nullptr;
    QWidget *m_contentWidget = nullptr;
};

#endif // INSTRUCTORVIEW_H
