# EduSched - College Course Scheduler - Qt/C++

A desktop application, built with Qt 6 (Widgets) and SQLite, for managing
university department course scheduling. It supports three roles - admin,
instructor, and student - each with a dedicated view, and includes an
automatic timetable generator with conflict checking and PDF export.

## Features

- **Role-based login** - single entry screen with Admin, Instructor, and
  Student flows (students log in by department/year/section, no password
  required).
- **Admin console**
  - Manage departments, instructors, and courses (add, delete, search, CSV
    import, sample CSV download).
  - Manage course-to-instructor assignments per department/year/section.
  - Generate a full weekly schedule automatically and view it by
    department/year/section.
  - Export the full schedule to PDF, or reset the database to seed data.
- **Instructor view** - personal weekly timetable and workload summary, with
  PDF export of their own schedule.
- **Student view** - course list and weekly timetable for their
  department/year/section, with PDF export.
- **Automatic scheduler** - backtracking constraint solver that places
  lecture/lab blocks across a 5-day, 8-period week while respecting
  instructor availability and weekly hour limits, and reports any
  unresolved constraints.
- **SQLite persistence** - the database is created and seeded automatically
  on first run.

## Tech Stack

- **C++17**
- **Qt 6** - `core`, `gui`, `widgets`, `sql` modules
- **SQLite** (via `QSqlDatabase`) for storage
- Qt's PDF/print pipeline for report export

## Project Structure

```
scheduler-qt/
├── main.cpp             # App entry point, DB init, window launch
├── mainwindow.h/.cpp     # Top-level window, page stack, routing between views
├── db_manager.h/.cpp     # SQLite schema, CRUD, CSV import, seeding
├── scheduler.h/.cpp      # Backtracking timetable generation algorithm
├── loginview.h/.cpp      # Role selection + login form
├── adminview.h/.cpp      # Admin console (records, relationships, scheduler)
├── instructorview.h/.cpp # Instructor timetable & workload view
├── studentview.h/.cpp    # Student timetable & course list view
├── pdf_exporter.h/.cpp   # PDF report generation for all three roles
└── scheduler.pro         # qmake project file
```

## Getting Started

### Prerequisites

- Qt 6 (Widgets + Sql modules) - developed against Qt 6.11 with MinGW 64-bit
  on Windows, but the code has no platform-specific dependencies.
- A C++17-capable compiler (MinGW, MSVC, GCC, or Clang).
- Qt Creator (recommended) or `qmake` + `make`/`mingw32-make` on the command
  line.

### Build with Qt Creator

1. Open `scheduler.pro` in Qt Creator.
2. Select a Qt 6 kit with the Widgets and Sql modules enabled.
3. Build and run (Ctrl+R).

### Build from the command line

```bash
qmake scheduler.pro
make          # or mingw32-make on Windows
```

The resulting binary is named `scheduler` (`scheduler.exe` on Windows).

### First Run

On first launch the app creates a local SQLite file
(`college_scheduler.db`) in the working directory and seeds it with:

- Five departments: Software Engineering, Computer Science, Data Science,
  Information Technology, Information Systems
- A default admin account:
  - **Username:** `admin`
  - **Password:** `admin123`

> Change or remove the default admin credentials before using this in any
> shared or production environment.

## Usage

1. **Admin** - log in with the default admin credentials to add
   departments, instructors, and courses (manually or via CSV import),
   assign courses to instructors, then generate and export the schedule.
2. **Instructor** - log in with the username/password created by the admin
   to view a personal timetable, workload, and export a PDF report.
3. **Student** - select department, year, and section (no password) to view
   the course list and weekly timetable, and export a PDF.

## CSV Import

The admin console supports importing instructors (and other record types)
from CSV. A sample template can be downloaded from within the app; the
expected instructor format is:

```
name,username,password,maxHoursPerWeek
Yared Nigusu,yared,yared123,16
```

## Notes

- The scheduler uses a backtracking algorithm (`scheduler.cpp`) to place
  lecture and lab blocks into a 5-day × 8-period grid while avoiding
  section/instructor double-booking and instructor weekly-hour overruns;
  unresolved conflicts are reported back to the admin rather than silently
  dropped.