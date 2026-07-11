#ifndef SCHEDULER_H
#define SCHEDULER_H

#include "db_manager.h"
#include <QString>
#include <QList>
#include <QMap>

using namespace std;

// Error struct
struct ConstraintError
{
    QString type; // "unassigned_instructor", "instructor_limit_exceeded" ...
    QString message;
    QString offendingEntity;
};

// result
struct ScheduleResult
{
    bool success;
    QList<ScheduleItem> schedule;
    QList<ConstraintError> errors;
};

// other structs
struct BlockToSchedule
{
    QString id;
    QString assignmentId;
    QString courseCode;
    QString departmentId;
    int year;
    QString section;
    QString instructorId;
    bool isLab;
    int size; // 1, 2, or 3 periods
};

struct BlockPlacement
{
    int day;         // 0 - 4
    int startPeriod; // 1 - 8
};

struct ScheduleGrid
{
    BlockToSchedule *cells[5][8];

    ScheduleGrid()
    {
        for (int day = 0; day < 5; ++day)
        {
            for (int period = 0; period < 8; ++period)
            {
                cells[day][period] = nullptr;
            }
        }
    }
};

class Scheduler
{
public:
    static ScheduleResult generate(
        const QList<Instructor> &instructors,
        const QList<Course> &courses,
        const QList<CourseAssignment> &assignments);

private:
    static bool solve(
        int index,
        BlockToSchedule *blocks,
        int blockCount,
        QMap<QString, BlockPlacement> &placements,
        QMap<QString, ScheduleGrid> &sectionGrids,
        QMap<QString, ScheduleGrid> &instGrids,
        const QList<Instructor> &instructors,
        QMap<QString, int> &failTrace,
        int &iterations);

    static bool canPlace(
        const BlockToSchedule &blk,
        int day,
        int startPeriod,
        const QMap<QString, ScheduleGrid> &sectionGrids,
        const QMap<QString, ScheduleGrid> &instGrids,
        const QList<Instructor> &instructors,
        QMap<QString, int> &failTrace);

    static void placeBlock(
        const BlockToSchedule &blk,
        int day,
        int startPeriod,
        QMap<QString, BlockPlacement> &placements,
        QMap<QString, ScheduleGrid> &sectionGrids,
        QMap<QString, ScheduleGrid> &instGrids,
        BlockToSchedule *blocks,
        int blockCount);

    static void removeBlock(
        const BlockToSchedule &blk,
        QMap<QString, BlockPlacement> &placements,
        QMap<QString, ScheduleGrid> &sectionGrids,
        QMap<QString, ScheduleGrid> &instGrids);
};

#endif
