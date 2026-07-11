#include "pdf_exporter.h"

#include <QDateTime>
#include <QFileInfo>
#include <QMarginsF>
#include <QMap>
#include <QPageLayout>
#include <QPageSize>
#include <QPdfWriter>
#include <QSet>
#include <QTextDocument>
#include <QSizeF>

namespace
{
    static QString periodLabel(int period)
    {
        if (period == 1)
            return "8:30-9:20 AM";
        if (period == 2)
            return "9:25-10:15 AM";
        if (period == 3)
            return "10:20-11:10 AM";
        if (period == 4)
            return "11:15-12:05 PM";
        if (period == 5)
            return "1:30-2:20 PM";
        if (period == 6)
            return "2:25-3:15 PM";
        if (period == 7)
            return "3:20-4:10 PM";
        return "4:15-5:05 PM";
    }

    static QString escapeText(const QString &text)
    {
        return text.toHtmlEscaped().replace("\n", "<br>");
    }

    static QString sectionTitle(const QString &deptId, int year, const QString &section)
    {
        return QString("%1 Year %2 - %3").arg(deptId).arg(year).arg(section);
    }

    static QMap<QString, Course> courseMap(const QList<Course> &courses)
    {
        QMap<QString, Course> map;
        for (int index = 0; index < courses.size(); ++index)
            map.insert(courses[index].code, courses[index]);
        return map;
    }

    static QMap<QString, Instructor> instructorMap(const QList<Instructor> &instructors)
    {
        QMap<QString, Instructor> map;
        for (int index = 0; index < instructors.size(); ++index)
            map.insert(instructors[index].id, instructors[index]);
        return map;
    }

    static QString scheduleCellHtml(const ScheduleItem &item, const QMap<QString, Course> &courses,
                                    const QMap<QString, Instructor> &instructors)
    {
        Course course = courses.value(item.courseCode);
        QString courseTitle = course.title.isEmpty() ? item.courseCode : course.title;
        QString instructorName = "Unassigned";
        Instructor inst = instructors.value(item.instructorId);
        if (!inst.id.isEmpty())
            instructorName = inst.name;

        QString kind = item.isLab ? "LAB" : "LECTURE";
        QString kindClass = item.isLab ? "lab" : "lecture";

        return QString(
                   "<div class='slot %1'>"
                   "<div class='badge'>%2</div>"
                   "<div class='course'>%3</div>"
                   "<div class='title'>%4</div>"
                   "<div class='meta'>%5</div>"
                   "</div>")
            .arg(kindClass, kind, escapeText(course.code.isEmpty() ? item.courseCode : course.code),
                 escapeText(courseTitle), escapeText(instructorName));
    }

    static QString buildTimetableTable(const QList<ScheduleItem> &schedule, const QMap<QString, Course> &courses,
                                       const QMap<QString, Instructor> &instructors)
    {
        QString html =
            "<table class='grid' border='1' cellspacing='0' cellpadding='0'>"
            "<tr><th>Time</th><th>Monday</th><th>Tuesday</th><th>Wednesday</th><th>Thursday</th><th>Friday</th></tr>";

        for (int period = 1; period <= 8; ++period)
        {
            QString rowLabel = QString("Period %1<br><span class='muted'>%2</span>").arg(period).arg(periodLabel(period));
            html += "<tr>";
            html += QString("<td class='time'>%1</td>").arg(rowLabel);

            for (int day = 0; day < 5; ++day)
            {
                QString cellText = "<div class='empty-cell'>&nbsp;</div>";
                for (int index = 0; index < schedule.size(); ++index)
                {
                    const ScheduleItem &item = schedule[index];
                    if (item.day == day && item.period == period)
                    {
                        cellText = scheduleCellHtml(item, courses, instructors);
                        break;
                    }
                }
                html += QString("<td>%1</td>").arg(cellText);
            }

            html += "</tr>";
            if (period == 4)
            {
                html += "<tr><td class='lunch' colspan='6'>Lunch Break</td></tr>";
            }
        }

        html += "</table>";
        return html;
    }

    static QString buildCourseListTable(const QList<ScheduleItem> &schedule, const QMap<QString, Course> &courses,
                                        const QMap<QString, Instructor> &instructors)
    {
        QSet<QString> courseCodes;
        for (int index = 0; index < schedule.size(); ++index)
            courseCodes.insert(schedule[index].courseCode);

        QString html = "<h3>Assigned Courses</h3><table class='list' border='1' cellspacing='0' cellpadding='0'><tr><th>Code</th><th>Title</th><th>Instructor</th><th>Type</th></tr>";
        for (auto it = courseCodes.constBegin(); it != courseCodes.constEnd(); ++it)
        {
            Course course = courses.value(*it);
            QString instructorName = "Unassigned";
            for (int index = 0; index < schedule.size(); ++index)
            {
                if (schedule[index].courseCode == *it)
                {
                    Instructor inst = instructors.value(schedule[index].instructorId);
                    if (!inst.id.isEmpty())
                        instructorName = inst.name;
                    break;
                }
            }

            html += QString("<tr><td>%1</td><td>%2</td><td>%3</td><td>%4</td></tr>")
                        .arg(escapeText(*it), escapeText(course.title), escapeText(instructorName),
                             course.hasLab ? "Lab + Lecture" : "Lecture Only");
        }
        html += "</table>";
        return html;
    }

    static bool writeHtmlPdf(const QString &filePath, const QString &html)
    {
        QPdfWriter writer(filePath);
        writer.setPageLayout(QPageLayout(QPageSize(QPageSize::A4), QPageLayout::Landscape, QMarginsF(12, 12, 12, 12)));
        writer.setResolution(300);

        QTextDocument document;
        document.setHtml(html);
        document.setPageSize(QSizeF(writer.width(), writer.height()));
        document.print(&writer);
        return true;
    }

    static QString pageShell(const QString &title, const QString &body)
    {
        return QString(
                   "<html><head><style>"
                   "body{font-family:Segoe UI,Arial,sans-serif;color:#111827;font-size:10pt;}"
                   "h1{font-size:18pt;margin:0 0 8px 0;}"
                   "h2{font-size:13pt;margin:18px 0 8px 0;}"
                   "h3{font-size:11pt;margin:14px 0 6px 0;}"
                   ".muted{color:#6B7280;font-size:8pt;}"
                   ".section{margin-bottom:22px;padding-bottom:10px;border-bottom:1px solid #E5E7EB;}"
                   ".grid,.list{width:100%%;border-collapse:collapse;table-layout:fixed;background:white;}"
                   ".grid th,.grid td,.list th,.list td{border:2px solid #475569;padding:16px 14px;vertical-align:top;}"
                   ".grid th,.list th{background:#1E3A5F;color:white;font-weight:700;}"
                   ".time{width:132px;background:#F8FAFC;font-weight:700;}"
                   ".lunch{background:#F1F5F9;text-align:center;font-weight:bold;letter-spacing:0.5px;}"
                   ".slot{min-height:92px;padding:10px 12px;line-height:1.25;}"
                   ".slot > *{display:block;}"
                   ".slot .badge{display:inline-block;font-size:7pt;font-weight:700;letter-spacing:1px;margin-bottom:6px;padding:2px 6px;border-radius:999px;}"
                   ".slot .course{font-size:9pt;font-weight:700;margin-bottom:3px;}"
                   ".slot .title{font-size:8pt;margin-bottom:4px;}"
                   ".slot .meta{font-size:7.5pt;color:#334155;}"
                   ".slot.lab{background:#FFF7ED;}"
                   ".slot.lab .badge{background:#FED7AA;color:#9A3412;}"
                   ".slot.lecture{background:#E0F2FE;}"
                   ".slot.lecture .badge{background:#BFDBFE;color:#1D4ED8;}"
                   ".empty-cell{min-height:92px;}"
                   "</style></head><body>"
                   "<h1>%1</h1>"
                   "<div class='muted'>Generated %2</div>%3</body></html>")
            .arg(escapeText(title), escapeText(QDateTime::currentDateTime().toString("yyyy-MM-dd hh:mm AP")), body);
    }

    static QList<ScheduleItem> filterSchedule(const QList<ScheduleItem> &schedule, const QString &deptId, int year,
                                              const QString &section, const QString &instructorId)
    {
        QList<ScheduleItem> filtered;
        for (int index = 0; index < schedule.size(); ++index)
        {
            const ScheduleItem &item = schedule[index];
            if (!deptId.isEmpty() && item.departmentId != deptId)
                continue;
            if (year > 0 && item.year != year)
                continue;
            if (!section.isEmpty() && item.section != section)
                continue;
            if (!instructorId.isEmpty() && item.instructorId != instructorId)
                continue;
            filtered.append(item);
        }
        return filtered;
    }

    static QString buildSectionReport(const QString &heading, const QList<ScheduleItem> &filtered,
                                      const QMap<QString, Course> &courses, const QMap<QString, Instructor> &instructors)
    {
        QString body;
        body += QString("<div class='section'><h2>%1</h2>").arg(escapeText(heading));
        body += "<div class='muted'>Lab sessions are shaded amber, lecture sessions are shaded blue.</div>";
        body += buildTimetableTable(filtered, courses, instructors);
        body += buildCourseListTable(filtered, courses, instructors);
        body += "</div>";
        return body;
    }
} // namespace

namespace PdfExporter
{
    bool exportAdminScheduleReport(DbManager *db, const QString &filePath)
    {
        QList<ScheduleItem> schedule = db->getSchedule();
        if (schedule.isEmpty())
            return false;

        QList<Course> coursesList = db->getCourses();
        QList<Instructor> instructorsList = db->getInstructors();
        QMap<QString, Course> courses = courseMap(coursesList);
        QMap<QString, Instructor> instructors = instructorMap(instructorsList);

        QList<Department> departments = db->getDepartments();
        QString body;
        for (int d = 0; d < departments.size(); ++d)
        {
            const Department &dept = departments[d];
            for (int year = 2; year <= dept.durationYears; ++year)
            {
                for (int sectionIndex = 0; sectionIndex < dept.sectionCount && sectionIndex < 5; ++sectionIndex)
                {
                    QString section = QString("Sec %1").arg(QChar('A' + sectionIndex));
                    QList<ScheduleItem> filtered = filterSchedule(schedule, dept.id, year, section, QString());
                    if (filtered.isEmpty())
                        continue;
                    body += buildSectionReport(sectionTitle(dept.id, year, section), filtered, courses, instructors);
                }
            }
        }

        if (body.isEmpty())
            return false;

        return writeHtmlPdf(filePath, pageShell("College Scheduler Report", body));
    }

    bool exportStudentTimetableReport(DbManager *db, const QString &filePath, const QString &deptId,
                                      int year, const QString &section)
    {
        QList<ScheduleItem> schedule = db->getSchedule();
        QList<ScheduleItem> filtered = filterSchedule(schedule, deptId, year, section, QString());
        if (filtered.isEmpty())
            return false;

        QMap<QString, Course> courses = courseMap(db->getCourses());
        QMap<QString, Instructor> instructors = instructorMap(db->getInstructors());

        QString body = buildSectionReport(sectionTitle(deptId, year, section), filtered, courses, instructors);
        return writeHtmlPdf(filePath, pageShell(QString("Student Timetable - %1").arg(sectionTitle(deptId, year, section)), body));
    }

    bool exportInstructorTimetableReport(DbManager *db, const QString &filePath, const QString &instructorId)
    {
        QList<ScheduleItem> schedule = db->getSchedule();
        QList<ScheduleItem> filtered = filterSchedule(schedule, QString(), -1, QString(), instructorId);
        if (filtered.isEmpty())
            return false;

        QMap<QString, Course> courses = courseMap(db->getCourses());
        QMap<QString, Instructor> instructors = instructorMap(db->getInstructors());

        QString instructorName = instructorId;
        if (instructors.contains(instructorId))
            instructorName = instructors.value(instructorId).name;

        QString body = buildSectionReport(QString("Instructor Timetable - %1").arg(instructorName), filtered, courses, instructors);
        return writeHtmlPdf(filePath, pageShell(QString("Instructor Timetable - %1").arg(instructorName), body));
    }
}