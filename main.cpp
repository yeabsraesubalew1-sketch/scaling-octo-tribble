// main.cpp
#include "mainwindow.h"
#include "db_manager.h"
#include <QApplication>
#include <QMessageBox>
#include <QFont>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    // ── App metadata ──────────
    app.setApplicationName("EduSched Pro");
    app.setApplicationVersion("1.0.0");
    app.setOrganizationName("College Scheduler");

    // ── Global font ──────────
    QFont font("Segoe UI", 9);
    font.setHintingPreference(QFont::PreferDefaultHinting);
    app.setFont(font);

    // ── Initialise SQLite database ─────────
    DbManager db;
    if (!db.initDb())
    {
        QMessageBox::critical(nullptr, "Database Error",
                              "Failed to initialise the SQLite database.\n"
                              "Make sure the application has write permission in its directory.");
        return 1;
    }

    // ── Launch main window ────
    MainWindow w(&db);
    w.setWindowTitle("EduSched");
    w.resize(1280, 800);
    w.show();

    return app.exec();
}
