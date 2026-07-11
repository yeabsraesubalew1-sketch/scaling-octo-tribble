#ifndef PDF_EXPORTER_H
#define PDF_EXPORTER_H

#include <QString>
#include "db_manager.h"

namespace PdfExporter
{
    bool exportAdminScheduleReport(DbManager *db, const QString &filePath);
    bool exportStudentTimetableReport(DbManager *db, const QString &filePath, const QString &deptId,
                                      int year, const QString &section);
    bool exportInstructorTimetableReport(DbManager *db, const QString &filePath, const QString &instructorId);
}

#endif // PDF_EXPORTER_H