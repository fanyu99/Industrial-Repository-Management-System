#pragma once
#include <QDialog>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QObject>
#include <QTextBrowser>
#include "AuditLogDto.h"

namespace Ui {
class AuditLogDetailDialog;
};

class AuditLogDetailDialog : public QDialog
{
    Q_OBJECT
public:
    enum class LineColumn {

    };
    explicit AuditLogDetailDialog(const AuditLogListItemDto &dto, QWidget *parent = nullptr);
    ~AuditLogDetailDialog();
    // 将jsonobject变为string
    QString tranJsonToString(const QJsonObject &json);
    // 设置dto
    void setDto(const AuditLogListItemDto &dto);
    // 更新UI
    void updateUI();

private:
    Ui::AuditLogDetailDialog *ui{nullptr};
    AuditLogListItemDto logDto;
    QLabel *idLabel{nullptr};
    QLabel *createdAtLabel{nullptr};
    QLabel *operatorLabel{nullptr};
    QLabel *actionLabel{nullptr};
    QLabel *targetTypeLabel{nullptr};
    QLabel *targetIdLabel{nullptr};
    QTextBrowser *textBrowser{nullptr};
};

