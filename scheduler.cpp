#include "scheduler.h"
#include <QMap>

static const int MAX_ITERATIONS = 40000;

namespace
{

    QString makeSectionKey(const QString &departmentId, int year, const QString &section)
    {
        return departmentId + "-" + QString::number(year) + "-" + section;
    }

    QString makeCourseLabel(const Course &course)
    {
        return course.code + " (" + course.title + ")";
    }

}

ScheduleResult Scheduler::generate(
    const QList<Instructor> &instructors,
    const QList<Course> &courses,
    const QList<CourseAssignment> &assignments)
{
    ScheduleResult result;
    result.success = false;

    // pre check 1: any assignments
    if (assignments.isEmpty())
    {
        result.errors.append({"no_courses",
                              "No course relationships or assignments have been added yet.", ""});
        return result;
    }

    // pre check 2: every assignment has an instructor
    for (int assignmentIndex = 0; assignmentIndex < assignments.size(); ++assignmentIndex)
    {
        const CourseAssignment &a = assignments.at(assignmentIndex);
        if (a.instructorId.isEmpty() || a.instructorId == "0")
        {
            QString name = a.courseCode;
            for (int courseIndex = 0; courseIndex < courses.size(); ++courseIndex)
            {
                const Course &c = courses.at(courseIndex);
                if (c.code == a.courseCode)
                {
                    name = makeCourseLabel(c);
                    break;
                }
            }
            result.errors.append({"unassigned_instructor",
                                  QString("The course ") + name + " in Department " + a.departmentId +
                                      ", Year " + QString::number(a.year) + ", " + a.section +
                                      " has no instructor assigned to it.",
                                  a.courseCode});
            return result;
        }
    }

    // pre check 3: instructor weekly hour limits passed
    QMap<QString, int> instHours;
    for (int assignmentIndex = 0; assignmentIndex < assignments.size(); ++assignmentIndex)
    {
        const CourseAssignment &a = assignments.at(assignmentIndex);
        for (int courseIndex = 0; courseIndex < courses.size(); ++courseIndex)
        {
            const Course &c = courses.at(courseIndex);
            if (c.code == a.courseCode)
            {
                int h = c.lectureHours + (c.hasLab ? c.labHours : 0);
                instHours[a.instructorId] += h;
                break;
            }
        }
    }
    for (QMap<QString, int>::const_iterator instHourIt = instHours.constBegin();
         instHourIt != instHours.constEnd();
         ++instHourIt)
    {
        for (int instructorIndex = 0; instructorIndex < instructors.size(); ++instructorIndex)
        {
            const Instructor &inst = instructors.at(instructorIndex);
            if (inst.id == instHourIt.key() && instHourIt.value() > inst.maxHoursPerWeek)
            {
                result.errors.append({"instructor_limit_exceeded",
                                      QString("Instructor ") + inst.name +
                                          " is assigned to teach " + QString::number(instHourIt.value()) +
                                          " hours in a week, which exceeds their legally mandated maximum of " +
                                          QString::number(inst.maxHoursPerWeek) +
                                          " hours under university guidelines.",
                                      inst.name});
                return result;
            }
        }
    }

    // pre check 4: section 40-hour cap
    QMap<QString, int> sectionHours;
    for (int assignmentIndex = 0; assignmentIndex < assignments.size(); ++assignmentIndex)
    {
        const CourseAssignment &a = assignments.at(assignmentIndex);
        QString key = makeSectionKey(a.departmentId, a.year, a.section);
        for (int courseIndex = 0; courseIndex < courses.size(); ++courseIndex)
        {
            const Course &c = courses.at(courseIndex);
            if (c.code == a.courseCode)
            {
                sectionHours[key] += c.lectureHours + (c.hasLab ? c.labHours : 0);
                break;
            }
        }
    }
    for (QMap<QString, int>::const_iterator sectionHourIt = sectionHours.constBegin();
         sectionHourIt != sectionHours.constEnd();
         ++sectionHourIt)
    {
        if (sectionHourIt.value() > 40)
        {
            QString key = sectionHourIt.key();
            int firstDash = key.indexOf('-');
            int secondDash = (firstDash >= 0) ? key.indexOf('-', firstDash + 1) : -1;
            QString departmentPart = key;
            QString yearPart;
            QString sectionPart;
            if (firstDash >= 0 && secondDash > firstDash)
            {
                departmentPart = key.left(firstDash);
                yearPart = key.mid(firstDash + 1, secondDash - firstDash - 1);
                sectionPart = key.mid(secondDash + 1);
            }
            result.errors.append({"insufficient_slots",
                                  QString("Department ") + departmentPart + " Year " + yearPart + " " + sectionPart +
                                      " has courses totalling " + QString::number(sectionHourIt.value()) +
                                      " hours. The available weekly slots are capped at 40 (5 days × 8 slots).",
                                  key});
            return result;
        }
    }

    // block preparation
    int blockCount = 0;
    for (int assignmentIndex = 0; assignmentIndex < assignments.size(); ++assignmentIndex)
    {
        const CourseAssignment &a = assignments.at(assignmentIndex);
        const Course *coursePtr = nullptr;
        for (int courseIndex = 0; courseIndex < courses.size(); ++courseIndex)
        {
            const Course &c = courses.at(courseIndex);
            if (c.code == a.courseCode)
            {
                coursePtr = &c;
                break;
            }
        }
        if (!coursePtr)
        {
            continue;
        }

        if (coursePtr->hasLab)
        {
            ++blockCount;
            if (coursePtr->lectureHours > 0)
            {
                ++blockCount;
            }
        }
        else
        {
            int lectureHours = coursePtr->lectureHours;
            while (lectureHours > 0)
            {
                ++blockCount;
                lectureHours -= (lectureHours >= 2) ? 2 : 1;
            }
        }
    }

    BlockToSchedule *blocks = new BlockToSchedule[blockCount];
    int blockIndex = 0;
    int blockId = 1;

    for (int assignmentIndex = 0; assignmentIndex < assignments.size(); ++assignmentIndex)
    {
        const CourseAssignment &a = assignments.at(assignmentIndex);
        const Course *coursePtr = nullptr;
        for (int courseIndex = 0; courseIndex < courses.size(); ++courseIndex)
        {
            const Course &c = courses.at(courseIndex);
            if (c.code == a.courseCode)
            {
                coursePtr = &c;
                break;
            }
        }
        if (!coursePtr)
        {
            continue;
        }

        if (coursePtr->hasLab)
        {
            // one lab block (size 3) + one lecture block (size = lectureHours)
            blocks[blockIndex++] = {QString("blk_") + QString::number(blockId++), a.id,
                                    coursePtr->code, a.departmentId, a.year, a.section,
                                    a.instructorId, true, coursePtr->labHours > 0 ? coursePtr->labHours : 3};
            if (coursePtr->lectureHours > 0)
            {
                blocks[blockIndex++] = {QString("blk_") + QString::number(blockId++), a.id,
                                        coursePtr->code, a.departmentId, a.year, a.section,
                                        a.instructorId, false, coursePtr->lectureHours};
            }
        }
        else
        {
            // split lecture into blocks of 2 and 1
            int left = coursePtr->lectureHours;
            while (left > 0)
            {
                int sz = (left >= 2) ? 2 : 1;
                blocks[blockIndex++] = {QString("blk_") + QString::number(blockId++), a.id,
                                        coursePtr->code, a.departmentId, a.year, a.section,
                                        a.instructorId, false, sz};
                left -= sz;
            }
        }
    }

    // Sort - large blocks first
    for (int outerIndex = 0; outerIndex < blockCount - 1; ++outerIndex)
    {
        bool swapped = false;
        for (int innerIndex = 0; innerIndex < blockCount - outerIndex - 1; ++innerIndex)
        {
            BlockToSchedule &leftBlock = blocks[innerIndex];
            BlockToSchedule &rightBlock = blocks[innerIndex + 1];
            bool shouldSwap = false;
            if (rightBlock.size > leftBlock.size)
            {
                shouldSwap = true;
            }
            else if (rightBlock.size == leftBlock.size && rightBlock.isLab && !leftBlock.isLab)
            {
                shouldSwap = true;
            }
            if (shouldSwap)
            {
                BlockToSchedule temp = leftBlock;
                leftBlock = rightBlock;
                rightBlock = temp;
                swapped = true;
            }
        }
        if (!swapped)
        {
            break;
        }
    }

    // initialise grids

    QMap<QString, ScheduleGrid> sectionGrids;
    QMap<QString, ScheduleGrid> instGrids;

    for (int assignmentIndex = 0; assignmentIndex < assignments.size(); ++assignmentIndex)
    {
        const CourseAssignment &a = assignments.at(assignmentIndex);
        QString sKey = makeSectionKey(a.departmentId, a.year, a.section);
        if (!sectionGrids.contains(sKey))
        {
            sectionGrids[sKey] = ScheduleGrid();
        }
        if (!instGrids.contains(a.instructorId))
        {
            instGrids[a.instructorId] = ScheduleGrid();
        }
    }

    // solve
    QMap<QString, BlockPlacement> placements;
    QMap<QString, int> failTrace;
    int iterations = 0;

    bool solved = solve(0, blocks, blockCount, placements, sectionGrids, instGrids,
                        instructors, failTrace, iterations);

    if (solved)
    {
        QList<ScheduleItem> scheduleItems;
        int itemId = 1;

        for (QMap<QString, BlockPlacement>::const_iterator placementIt = placements.constBegin();
             placementIt != placements.constEnd();
             ++placementIt)
        {
            const QString &blkId = placementIt.key();
            const BlockPlacement &loc = placementIt.value();

            BlockToSchedule *blk = nullptr;
            for (int blockLookupIndex = 0; blockLookupIndex < blockCount; ++blockLookupIndex)
            {
                if (blocks[blockLookupIndex].id == blkId)
                {
                    blk = &blocks[blockLookupIndex];
                    break;
                }
            }
            if (!blk)
                continue;

            for (int p = loc.startPeriod; p < loc.startPeriod + blk->size; ++p)
            {
                scheduleItems.append({QString("item_") + QString::number(itemId++),
                                      blk->departmentId, blk->year, blk->section,
                                      loc.day, p,
                                      blk->courseCode, blk->isLab, blk->instructorId});
            }
        }

        result.success = true;
        result.schedule = scheduleItems;
        delete[] blocks;
        return result;
    }

    // Error message
    QString errMsg = "Scheduling algorithm failed: could not find a conflict-free solution. ";
    QString topMessages[3];
    int topCounts[3] = {0, 0, 0};
    bool hasTraces = false;
    for (QMap<QString, int>::const_iterator failIt = failTrace.constBegin();
         failIt != failTrace.constEnd();
         ++failIt)
    {
        hasTraces = true;
        int count = failIt.value();
        QString message = failIt.key();
        for (int slotIndex = 0; slotIndex < 3; ++slotIndex)
        {
            if (count > topCounts[slotIndex])
            {
                for (int shiftIndex = 2; shiftIndex > slotIndex; --shiftIndex)
                {
                    topCounts[shiftIndex] = topCounts[shiftIndex - 1];
                    topMessages[shiftIndex] = topMessages[shiftIndex - 1];
                }
                topCounts[slotIndex] = count;
                topMessages[slotIndex] = message;
                break;
            }
        }
    }

    if (hasTraces)
    {
        errMsg += "Top constraints that blocked scheduling:\n";
        int rank = 1;
        for (int topIndex = 0; topIndex < 3; ++topIndex)
        {
            if (topCounts[topIndex] <= 0)
            {
                continue;
            }
            errMsg += QString::number(rank) + ". " + topMessages[topIndex] + "\n";
            ++rank;
        }
    }
    else
    {
        errMsg += "This may be due to complex lab sessions or instructor overlaps on all days.";
    }

    result.errors.append({"general_conflict", errMsg, ""});
    delete[] blocks;
    return result;
}

// canPlace

bool Scheduler::canPlace(
    const BlockToSchedule &blk,
    int day,
    int startPeriod,
    const QMap<QString, ScheduleGrid> &sectionGrids,
    const QMap<QString, ScheduleGrid> &instGrids,
    const QList<Instructor> &instructors,
    QMap<QString, int> &failTrace)
{
    int endPeriod = startPeriod + blk.size - 1;

    // Boundary checks
    if (endPeriod > 8)
        return false;

    bool startMorning = (startPeriod <= 4);
    bool endMorning = (endPeriod <= 4);
    if (startMorning != endMorning)
        return false;

    // grid overlap checks
    QString sKey = makeSectionKey(blk.departmentId, blk.year, blk.section);
    QMap<QString, ScheduleGrid>::const_iterator sectionIt = sectionGrids.constFind(sKey);
    QMap<QString, ScheduleGrid>::const_iterator instIt = instGrids.constFind(blk.instructorId);
    if (sectionIt == sectionGrids.constEnd() || instIt == instGrids.constEnd())
    {
        return false;
    }
    const ScheduleGrid &sGrid = sectionIt.value();
    const ScheduleGrid &iGrid = instIt.value();

    for (int p = startPeriod; p <= endPeriod; ++p)
    {
        int idx = p - 1;

        if (sGrid.cells[day][idx] != nullptr)
        {
            failTrace[QString("Section ") + sKey + " is busy at " + dayName(day) + " Period " +
                      QString::number(p)]++;
            return false;
        }

        if (iGrid.cells[day][idx] != nullptr)
        {
            BlockToSchedule *other = iGrid.cells[day][idx];
            QString instName = blk.instructorId;
            for (int instructorIndex = 0; instructorIndex < instructors.size(); ++instructorIndex)
            {
                const Instructor &i = instructors.at(instructorIndex);
                if (i.id == blk.instructorId)
                {
                    instName = i.name;
                    break;
                }
            }
            failTrace[QString("Instructor ") + instName + " has overlapping class with " + other->courseCode +
                      " in " + other->departmentId + " " + dayName(day) + " Period " +
                      QString::number(p)]++;
            return false;
        }
    }

    return true;
}

// placeBlock

void Scheduler::placeBlock(
    const BlockToSchedule &blk,
    int day,
    int startPeriod,
    QMap<QString, BlockPlacement> &placements,
    QMap<QString, ScheduleGrid> &sectionGrids,
    QMap<QString, ScheduleGrid> &instGrids,
    BlockToSchedule *blocks,
    int blockCount)
{
    placements[blk.id] = {day, startPeriod};

    BlockToSchedule *ptr = nullptr;
    for (int blockIndex = 0; blockIndex < blockCount; ++blockIndex)
    {
        if (blocks[blockIndex].id == blk.id)
        {
            ptr = &blocks[blockIndex];
            break;
        }
    }

    QString sKey = makeSectionKey(blk.departmentId, blk.year, blk.section);
    QMap<QString, ScheduleGrid>::iterator sectionIt = sectionGrids.find(sKey);
    QMap<QString, ScheduleGrid>::iterator instIt = instGrids.find(blk.instructorId);
    for (int p = startPeriod; p < startPeriod + blk.size; ++p)
    {
        int idx = p - 1;
        sectionIt.value().cells[day][idx] = ptr;
        instIt.value().cells[day][idx] = ptr;
    }
}

// removeBlock

void Scheduler::removeBlock(
    const BlockToSchedule &blk,
    QMap<QString, BlockPlacement> &placements,
    QMap<QString, ScheduleGrid> &sectionGrids,
    QMap<QString, ScheduleGrid> &instGrids)
{
    if (!placements.contains(blk.id))
        return;
    BlockPlacement loc = placements[blk.id];
    placements.remove(blk.id);

    QString sKey = makeSectionKey(blk.departmentId, blk.year, blk.section);
    QMap<QString, ScheduleGrid>::iterator sectionIt = sectionGrids.find(sKey);
    QMap<QString, ScheduleGrid>::iterator instIt = instGrids.find(blk.instructorId);
    for (int p = loc.startPeriod; p < loc.startPeriod + blk.size; ++p)
    {
        int idx = p - 1;
        sectionIt.value().cells[loc.day][idx] = nullptr;
        instIt.value().cells[loc.day][idx] = nullptr;
    }
}

// main solve (recursive backtracking)

bool Scheduler::solve(
    int index,
    BlockToSchedule *blocks,
    int blockCount,
    QMap<QString, BlockPlacement> &placements,
    QMap<QString, ScheduleGrid> &sectionGrids,
    QMap<QString, ScheduleGrid> &instGrids,
    const QList<Instructor> &instructors,
    QMap<QString, int> &failTrace,
    int &iterations)
{
    ++iterations;
    if (iterations > MAX_ITERATIONS)
        return false;
    if (index >= blockCount)
        return true; // all placed

    const BlockToSchedule &blk = blocks[index];

    for (int day = 0; day < 5; ++day)
    {
        for (int start = 1; start <= 8; ++start)
        {
            if (canPlace(blk, day, start, sectionGrids, instGrids, instructors, failTrace))
            {
                placeBlock(blk, day, start, placements, sectionGrids, instGrids, blocks, blockCount);
                if (solve(index + 1, blocks, blockCount, placements, sectionGrids, instGrids,
                          instructors, failTrace, iterations))
                    return true;
                removeBlock(blk, placements, sectionGrids, instGrids);
            }
        }
    }

    return false;
}
