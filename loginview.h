// loginview.h
#ifndef LOGINVIEW_H
#define LOGINVIEW_H

#include <QWidget>
#include <QLabel>
#include <QLineEdit>
#include <QComboBox>
#include <QPushButton>
#include <QStackedWidget>
#include <QButtonGroup>
#include <QRadioButton>
#include <QEvent>
#include "db_manager.h"

class LoginView : public QWidget
{
    Q_OBJECT

public:
    explicit LoginView(DbManager *db, QWidget *parent = nullptr);
    void reset(); // clear fields and error label

signals:
    void adminLoginRequested();
    void instructorLoginRequested(const Instructor &inst);
    void studentLoginRequested(const QString &deptId, int year, const QString &section);

private slots:
    void onRoleChanged(int id);
    void onLoginClicked();
    void onDeptChanged(int index);

private:
    void buildUi();
    void populateDeptCombo();
    void populateSectionCombo();
    void updateCredentialHint(int roleId);
    void showError(const QString &msg);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

    DbManager *m_db;

    // Role selector
    QButtonGroup *m_roleGroup = nullptr;
    QRadioButton *m_rbStudent = nullptr;
    QRadioButton *m_rbInstr = nullptr;
    QRadioButton *m_rbAdmin = nullptr;

    // Stacked form pages
    QStackedWidget *m_formStack = nullptr;

    // Student form
    QComboBox *m_deptCombo = nullptr;
    QComboBox *m_yearCombo = nullptr;
    QComboBox *m_sectionCombo = nullptr;

    // Credentials form (admin + instructor)
    QLineEdit *m_usernameEdit = nullptr;
    QLineEdit *m_passwordEdit = nullptr;
    QLabel *m_hintLabel = nullptr;

    // Shared
    QLabel *m_errorLabel = nullptr;
    QPushButton *m_loginBtn = nullptr;
};

#endif // LOGINVIEW_H
