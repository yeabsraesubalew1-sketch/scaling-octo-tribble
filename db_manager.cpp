#include "db_manager.h"

#include <QMap>

using namespace std;

DbManager::DbManager() {}

DbManager::~DbManager()
{
    if (db.isOpen())
        db.close();
}

bool DbManager::initDb()
{
    db = QSqlDatabase::addDatabase("QSQLITE");
    db.setDatabaseName("college_scheduler.db");

    if (!db.open())
    {
        qCritical() << "Cannot open database:" << db.lastError().text();
        return false;
    }

    QSqlQuery pragma;
    pragma.exec("PRAGMA journal_mode=WAL");
    pragma.exec("PRAGMA foreign_keys=ON");

    if (!createTables())
        return false;
    if (!migrateDepartmentSchemaIfNeeded())
        return false;
    if (!migrateInstructorSchemaIfNeeded())
        return false;
    if (!hasSeedData())
        seedInitialData();

    return true;
}

bool DbManager::createTables()
{
    QSqlQuery q;
    bool ok = true;

    ok &= q.exec(
        "CREATE TABLE IF NOT EXISTS admin ("
        "  username TEXT PRIMARY KEY,"
        "  password TEXT NOT NULL"
        ")");

    ok &= q.exec(
        "CREATE TABLE IF NOT EXISTS departments ("
        "  id           TEXT PRIMARY KEY,"
        "  name         TEXT NOT NULL,"
        "  durationYears INTEGER NOT NULL DEFAULT 4,"
        "  sectionCount INTEGER NOT NULL DEFAULT 3"
        ")");

    ok &= q.exec(
        "CREATE TABLE IF NOT EXISTS instructors ("
        "  id              INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  name            TEXT NOT NULL,"
        "  username        TEXT NOT NULL UNIQUE,"
        "  password        TEXT NOT NULL,"
        "  maxHoursPerWeek INTEGER NOT NULL DEFAULT 16"
        ")");

    ok &= q.exec(
        "CREATE TABLE IF NOT EXISTS courses ("
        "  code         TEXT PRIMARY KEY,"
        "  title        TEXT NOT NULL,"
        "  hasLab       INTEGER NOT NULL DEFAULT 0,"
        "  labHours     INTEGER NOT NULL DEFAULT 0,"
        "  lectureHours INTEGER NOT NULL DEFAULT 2"
        ")");

    ok &= q.exec(
        "CREATE TABLE IF NOT EXISTS assignments ("
        "  id           TEXT PRIMARY KEY,"
        "  departmentId TEXT NOT NULL,"
        "  year         INTEGER NOT NULL,"
        "  section      TEXT NOT NULL,"
        "  courseCode   TEXT NOT NULL,"
        "  instructorId INTEGER NOT NULL DEFAULT 0"
        ")");

    ok &= q.exec(
        "CREATE TABLE IF NOT EXISTS schedule ("
        "  id           TEXT PRIMARY KEY,"
        "  departmentId TEXT NOT NULL,"
        "  year         INTEGER NOT NULL,"
        "  section      TEXT NOT NULL,"
        "  day          INTEGER NOT NULL,"
        "  period       INTEGER NOT NULL,"
        "  courseCode   TEXT NOT NULL,"
        "  isLab        INTEGER NOT NULL DEFAULT 0,"
        "  instructorId INTEGER NOT NULL DEFAULT 0"
        ")");

    if (!ok)
        qWarning() << "Table creation error:" << q.lastError().text();

    return ok;
}

bool DbManager::migrateDepartmentSchemaIfNeeded()
{
    QSqlQuery q(db);
    q.exec("PRAGMA table_info(departments)");
    while (q.next())
    {
        if (q.value(1).toString() == "sectionCount")
            return true;
    }

    QSqlQuery alter(db);
    return alter.exec("ALTER TABLE departments ADD COLUMN sectionCount INTEGER NOT NULL DEFAULT 3");
}

bool DbManager::migrateInstructorSchemaIfNeeded()
{
    auto columnType = [this](const QString &tableName, const QString &columnName) -> QString
    {
        QSqlQuery q(db);
        q.exec("PRAGMA table_info(" + tableName + ")");
        while (q.next())
        {
            if (q.value(1).toString() == columnName)
            {
                return q.value(2).toString().toUpper();
            }
        }
        return QString();
    };

    QString instructorType = columnType("instructors", "id");
    QString assignmentType = columnType("assignments", "instructorId");
    QString scheduleType = columnType("schedule", "instructorId");

    if (instructorType.contains("INT") && assignmentType.contains("INT") && scheduleType.contains("INT"))
    {
        return true;
    }

    db.transaction();
    QSqlQuery q(db);
    q.exec("PRAGMA foreign_keys=OFF");

    struct OldInstructor
    {
        QString oldId;
        QString name;
        QString username;
        QString password;
        int maxHours;
    };

    QList<OldInstructor> oldInstructors;
    q.exec("SELECT id,name,username,password,maxHoursPerWeek FROM instructors ORDER BY rowid");
    while (q.next())
    {
        oldInstructors.append({q.value(0).toString(),
                               q.value(1).toString(),
                               q.value(2).toString(),
                               q.value(3).toString(),
                               q.value(4).toInt()});
    }

    QMap<QString, QString> idMap;

    q.exec("CREATE TABLE IF NOT EXISTS instructors_new ("
           "  id              INTEGER PRIMARY KEY AUTOINCREMENT,"
           "  name            TEXT NOT NULL,"
           "  username        TEXT NOT NULL UNIQUE,"
           "  password        TEXT NOT NULL,"
           "  maxHoursPerWeek INTEGER NOT NULL DEFAULT 16"
           ")");
    q.exec("CREATE TABLE IF NOT EXISTS assignments_new ("
           "  id           TEXT PRIMARY KEY,"
           "  departmentId TEXT NOT NULL,"
           "  year         INTEGER NOT NULL,"
           "  section      TEXT NOT NULL,"
           "  courseCode   TEXT NOT NULL,"
           "  instructorId INTEGER NOT NULL DEFAULT 0"
           ")");
    q.exec("CREATE TABLE IF NOT EXISTS schedule_new ("
           "  id           TEXT PRIMARY KEY,"
           "  departmentId TEXT NOT NULL,"
           "  year         INTEGER NOT NULL,"
           "  section      TEXT NOT NULL,"
           "  day          INTEGER NOT NULL,"
           "  period       INTEGER NOT NULL,"
           "  courseCode   TEXT NOT NULL,"
           "  isLab        INTEGER NOT NULL DEFAULT 0,"
           "  instructorId INTEGER NOT NULL DEFAULT 0"
           ")");

    q.exec("SELECT name,username,password,maxHoursPerWeek FROM instructors ORDER BY rowid");
    while (q.next())
    {
        QSqlQuery insertInstructor(db);
        insertInstructor.prepare("INSERT INTO instructors_new (name,username,password,maxHoursPerWeek) VALUES (?,?,?,?)");
        insertInstructor.addBindValue(q.value(0).toString());
        insertInstructor.addBindValue(q.value(1).toString());
        insertInstructor.addBindValue(q.value(2).toString());
        insertInstructor.addBindValue(q.value(3).toInt());
        if (!insertInstructor.exec())
        {
            db.rollback();
            q.exec("PRAGMA foreign_keys=ON");
            return false;
        }
        QString oldId = oldInstructors.value(idMap.size()).oldId;
        idMap.insert(oldId, insertInstructor.lastInsertId().toString());
    }

    q.exec("SELECT id,departmentId,year,section,courseCode,instructorId FROM assignments ORDER BY rowid");
    while (q.next())
    {
        QString oldInstructorId = q.value(5).toString();
        QString mappedInstructorId = oldInstructorId.isEmpty() || oldInstructorId == "0"
                                         ? QStringLiteral("0")
                                         : idMap.value(oldInstructorId, QStringLiteral("0"));
        QSqlQuery insertAssignment(db);
        insertAssignment.prepare("INSERT INTO assignments_new (id,departmentId,year,section,courseCode,instructorId) VALUES (?,?,?,?,?,?)");
        insertAssignment.addBindValue(q.value(0).toString());
        insertAssignment.addBindValue(q.value(1).toString());
        insertAssignment.addBindValue(q.value(2).toInt());
        insertAssignment.addBindValue(q.value(3).toString());
        insertAssignment.addBindValue(q.value(4).toString());
        insertAssignment.addBindValue(mappedInstructorId.toInt());
        if (!insertAssignment.exec())
        {
            db.rollback();
            q.exec("PRAGMA foreign_keys=ON");
            return false;
        }
    }

    q.exec("SELECT id,departmentId,year,section,day,period,courseCode,isLab,instructorId FROM schedule ORDER BY rowid");
    while (q.next())
    {
        QString oldInstructorId = q.value(8).toString();
        QString mappedInstructorId = oldInstructorId.isEmpty() || oldInstructorId == "0"
                                         ? QStringLiteral("0")
                                         : idMap.value(oldInstructorId, QStringLiteral("0"));
        QSqlQuery insertSchedule(db);
        insertSchedule.prepare("INSERT INTO schedule_new (id,departmentId,year,section,day,period,courseCode,isLab,instructorId) VALUES (?,?,?,?,?,?,?,?,?)");
        insertSchedule.addBindValue(q.value(0).toString());
        insertSchedule.addBindValue(q.value(1).toString());
        insertSchedule.addBindValue(q.value(2).toInt());
        insertSchedule.addBindValue(q.value(3).toString());
        insertSchedule.addBindValue(q.value(4).toInt());
        insertSchedule.addBindValue(q.value(5).toInt());
        insertSchedule.addBindValue(q.value(6).toString());
        insertSchedule.addBindValue(q.value(7).toBool() ? 1 : 0);
        insertSchedule.addBindValue(mappedInstructorId.toInt());
        if (!insertSchedule.exec())
        {
            db.rollback();
            q.exec("PRAGMA foreign_keys=ON");
            return false;
        }
    }

    q.exec("DROP TABLE instructors");
    q.exec("DROP TABLE assignments");
    q.exec("DROP TABLE schedule");
    q.exec("ALTER TABLE instructors_new RENAME TO instructors");
    q.exec("ALTER TABLE assignments_new RENAME TO assignments");
    q.exec("ALTER TABLE schedule_new RENAME TO schedule");
    q.exec("PRAGMA foreign_keys=ON");

    if (!db.commit())
        return false;

    return true;
}

bool DbManager::hasSeedData()
{
    QSqlQuery q("SELECT COUNT(*) FROM departments");
    if (q.next())
        return q.value(0).toInt() > 0;
    return false;
}

bool DbManager::seedInitialData()
{
    db.transaction();
    QSqlQuery q;

    // Admin
    q.prepare("INSERT OR IGNORE INTO admin (username, password) VALUES (?,?)");
    q.addBindValue("admin");
    q.addBindValue("admin123");
    q.exec();

    // Departments
    const Department depts[] = {
        {"SE", "Software Engineering", 5, 3},
        {"CS", "Computer Science", 4, 3},
        {"DS", "Data Science", 4, 3},
        {"IT", "Information Technology", 4, 3},
        {"IS", "Information Systems", 4, 3}};
    for (int index = 0; index < 5; ++index)
    {
        const Department &d = depts[index];
        q.prepare("INSERT OR IGNORE INTO departments (id,name,durationYears,sectionCount) VALUES (?,?,?,?)");
        q.addBindValue(d.id);
        q.addBindValue(d.name);
        q.addBindValue(d.durationYears);
        q.addBindValue(d.sectionCount);
        q.exec();
    }

    // Instructors
    const Instructor insts[] = {
        {QString(), "Dr. Abebe Kebede", "abebe", "123", 16},
        {QString(), "Dr. Bethelhem Yohannes", "betty", "123", 16},
        {QString(), "Lecturer Dawit Tesfaye", "dawit", "123", 14},
        {QString(), "Prof. Elias Hailu", "elias", "123", 16},
        {QString(), "Lecturer Frehiwot Girma", "frehiwot", "123", 12}};
    for (int index = 0; index < 5; ++index)
    {
        const Instructor &i = insts[index];
        q.prepare("INSERT OR IGNORE INTO instructors (name,username,password,maxHoursPerWeek) VALUES (?,?,?,?)");
        q.addBindValue(i.name);
        q.addBindValue(i.username);
        q.addBindValue(i.password);
        q.addBindValue(i.maxHoursPerWeek);
        q.exec();
    }

    // Courses
    struct CourseInit
    {
        QString code;
        QString title;
        bool hasLab;
        int labH;
        int lectH;
    };
    const CourseInit cs[] = {
        {"SE-2112", "Object Oriented Programming", true, 3, 2},
        {"CoSc-2011", "Data Structures and Algorithms", true, 3, 2},
        {"CoSc-3012", "Database Systems", true, 3, 2},
        {"SeEng-3211", "Software Requirements Eng.", false, 0, 3},
        {"IS-3121", "Enterprise Architecture", false, 0, 2},
        {"IT-2201", "Computer Networks", true, 3, 2},
        {"DS-3101", "Applied Machine Learning", true, 3, 2},
        {"CoSc-4112", "Compiler Design", false, 0, 3},
        {"SeEng-4212", "Software Architecture", false, 0, 2}};
    for (int index = 0; index < 9; ++index)
    {
        const CourseInit &c = cs[index];
        q.prepare("INSERT OR IGNORE INTO courses (code,title,hasLab,labHours,lectureHours) VALUES (?,?,?,?,?)");
        q.addBindValue(c.code);
        q.addBindValue(c.title);
        q.addBindValue(c.hasLab ? 1 : 0);
        q.addBindValue(c.labH);
        q.addBindValue(c.lectH);
        q.exec();
    }

    // Assignments
    struct AssignInit
    {
        QString id;
        QString dept;
        int yr;
        QString sec;
        QString code;
        QString inst;
    };
    const AssignInit as[] = {
        {"assign-se-y2-c1-s1", "SE", 2, "Sec A", "SE-2112", "2"},
        {"assign-se-y2-c2-s1", "SE", 2, "Sec A", "CoSc-2011", "3"},
        {"assign-se-y2-c1-s2", "SE", 2, "Sec B", "SE-2112", "2"},
        {"assign-cs-y3-c1-s1", "CS", 3, "Sec A", "CoSc-3012", "1"},
        {"assign-cs-y3-c2-s1", "CS", 3, "Sec A", "SeEng-3211", "4"},
        {"assign-ds-y3-c1-s1", "DS", 3, "Sec A", "DS-3101", "1"},
        {"assign-it-y2-c1-s1", "IT", 2, "Sec A", "IT-2201", "5"}};
    for (int index = 0; index < 7; ++index)
    {
        const AssignInit &a = as[index];
        q.prepare("INSERT OR IGNORE INTO assignments (id,departmentId,year,section,courseCode,instructorId) VALUES (?,?,?,?,?,?)");
        q.addBindValue(a.id);
        q.addBindValue(a.dept);
        q.addBindValue(a.yr);
        q.addBindValue(a.sec);
        q.addBindValue(a.code);
        q.addBindValue(a.inst);
        q.exec();
    }

    return db.commit();
}

// Admin auth

bool DbManager::checkAdminCredentials(const QString &username, const QString &password)
{
    QSqlQuery q;
    q.prepare("SELECT 1 FROM admin WHERE username=? AND password=?");
    q.addBindValue(username);
    q.addBindValue(password);
    q.exec();
    return q.next();
}

// Instructor auth

Instructor DbManager::findInstructor(const QString &username, const QString &password)
{
    QSqlQuery q;
    q.prepare("SELECT id,name,username,password,maxHoursPerWeek FROM instructors "
              "WHERE LOWER(username)=LOWER(?) AND password=?");
    q.addBindValue(username);
    q.addBindValue(password);
    q.exec();
    if (q.next())
    {
        return {q.value(0).toString(), q.value(1).toString(),
                q.value(2).toString(), q.value(3).toString(),
                q.value(4).toInt()};
    }
    return {};
}

// Departments

QList<Department> DbManager::getDepartments()
{
    QList<Department> list;
    QSqlQuery q("SELECT id,name,durationYears,sectionCount FROM departments ORDER BY id");
    while (q.next())
        list.append({q.value(0).toString(), q.value(1).toString(), q.value(2).toInt(), q.value(3).toInt()});
    return list;
}

bool DbManager::addDepartment(const Department &d)
{
    QSqlQuery q;
    q.prepare("INSERT INTO departments (id,name,durationYears,sectionCount) VALUES (?,?,?,?)");
    q.addBindValue(d.id.toUpper());
    q.addBindValue(d.name);
    q.addBindValue(d.durationYears);
    q.addBindValue(d.sectionCount);
    return q.exec();
}

bool DbManager::deleteDepartment(const QString &id)
{
    db.transaction();
    QSqlQuery q;
    q.prepare("DELETE FROM departments WHERE id=?");
    q.addBindValue(id);
    q.exec();
    q.prepare("DELETE FROM assignments WHERE departmentId=?");
    q.addBindValue(id);
    q.exec();
    q.prepare("DELETE FROM schedule WHERE departmentId=?");
    q.addBindValue(id);
    q.exec();
    return db.commit();
}

// Instructors

QList<Instructor> DbManager::getInstructors()
{
    QList<Instructor> list;
    QSqlQuery q("SELECT id,name,username,password,maxHoursPerWeek FROM instructors ORDER BY name");
    while (q.next())
        list.append({q.value(0).toString(), q.value(1).toString(),
                     q.value(2).toString(), q.value(3).toString(), q.value(4).toInt()});
    return list;
}

bool DbManager::addInstructor(const Instructor &i)
{
    QSqlQuery q;
    q.prepare("INSERT INTO instructors (name,username,password,maxHoursPerWeek) VALUES (?,?,?,?)");
    q.addBindValue(i.name);
    q.addBindValue(i.username.toLower());
    q.addBindValue(i.password);
    q.addBindValue(i.maxHoursPerWeek);
    return q.exec();
}

bool DbManager::deleteInstructor(const QString &id)
{
    db.transaction();
    QSqlQuery q;
    q.prepare("DELETE FROM instructors WHERE id=?");
    q.addBindValue(id.toInt());
    q.exec();

    q.prepare("UPDATE assignments SET instructorId=0 WHERE instructorId=?");
    q.addBindValue(id.toInt());
    q.exec();
    return db.commit();
}

// Courses

QList<Course> DbManager::getCourses()
{
    QList<Course> list;
    QSqlQuery q("SELECT code,title,hasLab,labHours,lectureHours FROM courses ORDER BY code");
    while (q.next())
        list.append({q.value(0).toString(), q.value(1).toString(),
                     q.value(2).toBool(), q.value(3).toInt(), q.value(4).toInt()});
    return list;
}

bool DbManager::addCourse(const Course &c)
{
    QSqlQuery q;
    q.prepare("INSERT INTO courses (code,title,hasLab,labHours,lectureHours) VALUES (?,?,?,?,?)");
    q.addBindValue(c.code.toUpper());
    q.addBindValue(c.title);
    q.addBindValue(c.hasLab ? 1 : 0);
    q.addBindValue(c.labHours);
    q.addBindValue(c.lectureHours);
    return q.exec();
}

bool DbManager::deleteCourse(const QString &code)
{
    db.transaction();
    QSqlQuery q;
    q.prepare("DELETE FROM courses WHERE code=?");
    q.addBindValue(code);
    q.exec();
    q.prepare("DELETE FROM assignments WHERE courseCode=?");
    q.addBindValue(code);
    q.exec();
    return db.commit();
}

// Assignments

QList<CourseAssignment> DbManager::getAssignments()
{
    QList<CourseAssignment> list;
    QSqlQuery q("SELECT id,departmentId,year,section,courseCode,instructorId FROM assignments");
    while (q.next())
        list.append({q.value(0).toString(), q.value(1).toString(), q.value(2).toInt(),
                     q.value(3).toString(), q.value(4).toString(), q.value(5).toString()});
    return list;
}

bool DbManager::addAssignment(const CourseAssignment &a)
{
    QSqlQuery q;
    q.prepare("INSERT INTO assignments (id,departmentId,year,section,courseCode,instructorId) "
              "VALUES (?,?,?,?,?,?)");
    q.addBindValue(a.id);
    q.addBindValue(a.departmentId);
    q.addBindValue(a.year);
    q.addBindValue(a.section);
    q.addBindValue(a.courseCode);
    q.addBindValue(a.instructorId);
    return q.exec();
}

bool DbManager::deleteAssignment(const QString &id)
{
    QSqlQuery q;
    q.prepare("DELETE FROM assignments WHERE id=?");
    q.addBindValue(id);
    return q.exec();
}

bool DbManager::updateAssignmentInstructor(const QString &id, const QString &instructorId)
{
    QSqlQuery q;
    q.prepare("UPDATE assignments SET instructorId=? WHERE id=?");
    q.addBindValue(instructorId.toInt());
    q.addBindValue(id);
    return q.exec();
}

// Schedule

QList<ScheduleItem> DbManager::getSchedule()
{
    QList<ScheduleItem> list;
    QSqlQuery q("SELECT id,departmentId,year,section,day,period,courseCode,isLab,instructorId FROM schedule");
    while (q.next())
        list.append({q.value(0).toString(), q.value(1).toString(), q.value(2).toInt(),
                     q.value(3).toString(), q.value(4).toInt(), q.value(5).toInt(),
                     q.value(6).toString(), q.value(7).toBool(), q.value(8).toString()});
    return list;
}

bool DbManager::clearSchedule()
{
    QSqlQuery q("DELETE FROM schedule");
    return q.exec();
}

bool DbManager::saveSchedule(const QList<ScheduleItem> &items)
{
    db.transaction();
    QSqlQuery q;
    q.exec("DELETE FROM schedule");

    for (int itemIndex = 0; itemIndex < items.size(); ++itemIndex)
    {
        const ScheduleItem &s = items.at(itemIndex);
        q.prepare("INSERT INTO schedule (id,departmentId,year,section,day,period,courseCode,isLab,instructorId) "
                  "VALUES (?,?,?,?,?,?,?,?,?)");
        q.addBindValue(s.id);
        q.addBindValue(s.departmentId);
        q.addBindValue(s.year);
        q.addBindValue(s.section);
        q.addBindValue(s.day);
        q.addBindValue(s.period);
        q.addBindValue(s.courseCode);
        q.addBindValue(s.isLab ? 1 : 0);
        q.addBindValue(s.instructorId.toInt());
        if (!q.exec())
        {
            db.rollback();
            return false;
        }
    }
    return db.commit();
}

// CSV import

bool DbManager::importDepartments(const QList<Department> &depts, QString &errorOut)
{
    QList<Department> existing = getDepartments();
    for (int deptIndex = 0; deptIndex < depts.size(); ++deptIndex)
    {
        const Department &d = depts.at(deptIndex);
        for (int existingIndex = 0; existingIndex < existing.size(); ++existingIndex)
        {
            const Department &e = existing.at(existingIndex);
            if (e.id.toLower() == d.id.toLower())
            {
                errorOut = QString("Collision error: Department ID \"") + d.id +
                           QString("\" already exists. CSV rollback executed.");
                return false;
            }
        }
    }
    db.transaction();
    QSqlQuery q;
    for (int deptIndex = 0; deptIndex < depts.size(); ++deptIndex)
    {
        const Department &d = depts.at(deptIndex);
        q.prepare("INSERT INTO departments (id,name,durationYears,sectionCount) VALUES (?,?,?,?)");
        q.addBindValue(d.id.toUpper());
        q.addBindValue(d.name);
        q.addBindValue(d.durationYears);
        q.addBindValue(d.sectionCount);
        if (!q.exec())
        {
            errorOut = q.lastError().text();
            db.rollback();
            return false;
        }
    }
    return db.commit();
}

bool DbManager::importInstructors(const QList<Instructor> &insts, QString &errorOut)
{
    QList<Instructor> existing = getInstructors();
    for (int instIndex = 0; instIndex < insts.size(); ++instIndex)
    {
        const Instructor &i = insts.at(instIndex);
        for (int existingIndex = 0; existingIndex < existing.size(); ++existingIndex)
        {
            const Instructor &e = existing.at(existingIndex);
            if (e.username.toLower() == i.username.toLower())
            {
                errorOut = QString("Collision error: Instructor username \"") + i.username +
                           QString("\" already taken. CSV rollback executed.");
                return false;
            }
        }
    }
    db.transaction();
    QSqlQuery q;
    for (int instIndex = 0; instIndex < insts.size(); ++instIndex)
    {
        const Instructor &i = insts.at(instIndex);
        q.prepare("INSERT INTO instructors (name,username,password,maxHoursPerWeek) VALUES (?,?,?,?)");
        q.addBindValue(i.name);
        q.addBindValue(i.username.toLower());
        q.addBindValue(i.password);
        q.addBindValue(i.maxHoursPerWeek);
        if (!q.exec())
        {
            errorOut = q.lastError().text();
            db.rollback();
            return false;
        }
    }
    return db.commit();
}

bool DbManager::importCourses(const QList<Course> &courses, QString &errorOut)
{
    QList<Course> existing = getCourses();
    for (int courseIndex = 0; courseIndex < courses.size(); ++courseIndex)
    {
        const Course &c = courses.at(courseIndex);
        for (int existingIndex = 0; existingIndex < existing.size(); ++existingIndex)
        {
            const Course &e = existing.at(existingIndex);
            if (e.code.toLower() == c.code.toLower())
            {
                errorOut = QString("Collision error: Course Code \"") + c.code +
                           QString("\" already exists. SQLite transaction rolled back.");
                return false;
            }
        }
    }
    db.transaction();
    QSqlQuery q;
    for (int courseIndex = 0; courseIndex < courses.size(); ++courseIndex)
    {
        const Course &c = courses.at(courseIndex);
        q.prepare("INSERT INTO courses (code,title,hasLab,labHours,lectureHours) VALUES (?,?,?,?,?)");
        q.addBindValue(c.code.toUpper());
        q.addBindValue(c.title);
        q.addBindValue(c.hasLab ? 1 : 0);
        q.addBindValue(c.labHours);
        q.addBindValue(c.lectureHours);
        if (!q.exec())
        {
            errorOut = q.lastError().text();
            db.rollback();
            return false;
        }
    }
    return db.commit();
}

// Reset

void DbManager::resetToSeeds()
{
    QSqlQuery q;
    q.exec("DELETE FROM schedule");
    q.exec("DELETE FROM assignments");
    q.exec("DELETE FROM courses");
    q.exec("DELETE FROM instructors");
    q.exec("DELETE FROM departments");
    q.exec("DELETE FROM admin");
    q.exec("DELETE FROM sqlite_sequence WHERE name='instructors'");
    seedInitialData();
}
