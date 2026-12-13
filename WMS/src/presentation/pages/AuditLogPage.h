#pragma once
#include <QCheckBox>
#include <QComboBox>
#include <QDateTimeEdit>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableView>
#include <QUuid>
#include <QWidget>
#include "AppError.h"
#include "AuditLogDetailDialog.h"
#include "AuditLogService.h"
#include "AuditLogTableModel.h"
#include "Logger.h"
#include "PageDto.h"
#include "PageNavigator.h"
#include "Permission.h"
#include <optional>

namespace Ui {
class AuditLogPage;
}

enum class AuditLogPageState {
    Idle,
    Loading,
    Ready,
    Error,
    Empty
};

class AuditLogPage : public QWidget {
    Q_OBJECT
public:
    explicit AuditLogPage(QWidget* parent = nullptr);
    void init(AuditLogService* auditLogService, AuditLogTableModel* tableModel);
    AuditLogPage(AuditLogService* auditLogService,
        AuditLogTableModel* tableModel,
        QWidget* parent = nullptr);
    ~AuditLogPage();

    void reloadCurrentPage();
    void setCurrentUser(const AuthenticatedUser& user);
    void clearCurrentUser();
    void setPageState(AuditLogPageState state);
    [[nodiscard]] AuditLogPageState currentPageState() const noexcept { return currentPageState_; }
    void showOperationError(const AppError& error);
    void showErrorMessage(const QString& message);
    void showInformationMessage(const QString& message);

    AuditLogFilter readFilterFromControls() const;
    void resetFilterControls();

public slots:
    void onSearchClicked();
    void onClearSearchClicked();
    void onReloadClicked();
    void onDetailClicked();

private slots:
    void onAuditLogsListed(QUuid opRequestId, const AuditLogPageResult& result); // 审计日志分页结果

private:
    Ui::AuditLogPage* ui { nullptr };

    void connectAuditLogServiceSignals(); // 连接审计日志服务的结果信号
    void goToPage(int page);
    void fetchCurrentWindow();
    QUuid auditLogsListedOpRequestId_; // 查询的最新操作请求ID

    AuditLogFilter currentFilter_;
    PageRequest currentRequest_;
    AuditLogPageState currentPageState_ { AuditLogPageState::Idle };
    std::optional<AuthenticatedUser> currentUser_;

    // 搜索控件
    QLineEdit* keywordEdit_ { nullptr };
    QLineEdit* operatorEdit_ { nullptr };
    QComboBox* actionCombo_ { nullptr };
    QComboBox* targetTypeCombo_ { nullptr };
    QCheckBox* fromCheck_ { nullptr };
    QCheckBox* toCheck_ { nullptr };
    QDateTimeEdit* fromEdit_ { nullptr };
    QDateTimeEdit* toEdit_ { nullptr };
    QPushButton* searchBtn_ { nullptr };
    QPushButton* clearSearchBtn_ { nullptr };

    // 操作按钮
    QPushButton* reloadBtn_ { nullptr };
    QPushButton* detailBtn_ { nullptr };

    // 视图
    QTableView* tableView_ { nullptr };
    QLabel* emptyLabel_ { nullptr };
    QItemSelectionModel* selectionModel_ { nullptr };
    PageNavigator* pageNavigator_ { nullptr };

    // 服务与模型
    AuditLogService* auditLogService_ { nullptr };
    AuditLogTableModel* tableModel_ { nullptr };

    std::optional<AuditLogListItemDto> selectedAuditLogDto() const;
    void updateActions();
    QString errorToTitle(const AppError& error) const;
    LogContext log_ { Logger::instance(), QStringLiteral("AuditLogPage") }; // 日志上下文
};
