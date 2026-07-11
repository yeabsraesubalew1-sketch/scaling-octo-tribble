// studentview.h
#ifndef STUDENTVIEW_H
#define STUDENTVIEW_H

#include <QWidget>
#include <QLabel>
#include <QTableWidget>
#include <QListWidget>
#include <QPushButton>
#include <QGroupBox>
#include <QScrollArea>
#include <QFrame>
#include "db_manager.h"

class StudentView : public QWidget
{
    Q_OBJECT

public:
    explicit StudentView(DbManager *db, QWidget *parent = nullptr);
    void loadStudent(const QString &deptId, int year, const QString &section);
    void downloadPdfReport();

signals:
    void logoutRequested();

private:
    void buildUi();
    void refreshCourseList();
    void refreshTimetable();

    DbManager *m_db;

    // Student context
    QString m_deptId;
    int m_year = 2;
    QString m_section;

    // Widgets
    QLabel *m_headerLabel = nullptr;
    QListWidget *m_courseList = nullptr;
    QTableWidget *m_schedTable = nullptr;
    QLabel *m_emptyLabel = nullptr;
    QWidget *m_contentWidget = nullptr;
};

#endif // STUDENTVIEW_H
