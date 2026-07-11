// db_manager.h
#ifndef DB_MANAGER_H
#define DB_MANAGER_H

#include <QtSql/QSqlDatabase>
#include <QtSql/QSqlQuery>
#include <QtSql/QSqlError>
#include <QString>
#include <QList>
#include <QDebug>
#include <QVariant>
#include <QDateTime>

using namespace std;

// structs

struct Department
{
    QString id; // e.g. "SE", "CS"
    QString name;
    int durationYears;
    int sectionCount;
};

struct Instructor
{
    QString id;
    QString name;
    QString username;
    QString password;
    int maxHoursPerWeek;
};

struct Course
{
    QString code; // e.g. "CoSc-2011"
    QString title;
    bool hasLab;
    int labHours;     // 0 or 3
    int lectureHours; // 1, 2, or 3
};

struct CourseAssignment
{
    QString id;
    QString departmentId;
    int year;        // 2 - 5
    QString section; // "Sec A" - "Sec E"
    QString courseCode;
    QString instructorId; // "0" if unassigned
};

struct ScheduleItem
{
    QString id;
    QString departmentId;
    int year;
    QString section;
    int day;    // 0 = Monday
    int period; // 1 - 8
    QString courseCode;
    bool isLab;
    QString instructorId; // "0" if unassigned
};

// Period timing helper

inline QString periodTime(int p)
{
    switch (p)
    {
    case 1:
        return "8:30-9:20 AM";
    case 2:
        return "9:25-10:15 AM";
    case 3:
        return "10:20-11:10 AM";
    case 4:
        return "11:15-12:05 PM";
    case 5:
        return "1:30-2:20 PM";
    case 6:
        return "2:25-3:15 PM";
    case 7:
        return "3:20-4:10 PM";
    case 8:
        return "4:15-5:05 PM";
    default:
        return "";
    }
}

inline QString dayName(int d)
{
    switch (d)
    {
    case 0:
        return "Monday";
    case 1:
        return "Tuesday";
    case 2:
        return "Wednesday";
    case 3:
        return "Thursday";
    case 4:
        return "Friday";
    default:
        return "";
    }
}

class DbManager
{
public:
    DbManager();
    ~DbManager();

    bool initDb();

    // auths
    bool checkAdminCredentials(const QString &username, const QString &password);
    Instructor findInstructor(const QString &username, const QString &password);

    // departments
    QList<Department> getDepartments();
    bool addDepartment(const Department &d);
    bool deleteDepartment(const QString &id);

    // instructors
    QList<Instructor> getInstructors();
    bool addInstructor(const Instructor &i);
    bool deleteInstructor(const QString &id);

    // Courses
    QList<Course> getCourses();
    bool addCourse(const Course &c);
    bool deleteCourse(const QString &code);

    // Assignments
    QList<CourseAssignment> getAssignments();
    bool addAssignment(const CourseAssignment &a);
    bool deleteAssignment(const QString &id);
    bool updateAssignmentInstructor(const QString &id, const QString &instructorId);

    // Schedule
    QList<ScheduleItem> getSchedule();
    bool saveSchedule(const QList<ScheduleItem> &items);
    bool clearSchedule();

    // CSV import
    bool importDepartments(const QList<Department> &depts, QString &errorOut);
    bool importInstructors(const QList<Instructor> &insts, QString &errorOut);
    bool importCourses(const QList<Course> &courses, QString &errorOut);

    // Reset
    void resetToSeeds();

private:
    QSqlDatabase db;

    bool createTables();
    bool migrateDepartmentSchemaIfNeeded();
    bool migrateInstructorSchemaIfNeeded();
    bool seedInitialData();
    bool hasSeedData();
};

#endif
