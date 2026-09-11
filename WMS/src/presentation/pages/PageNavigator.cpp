#include "PageNavigator.h"
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include "ui_PageNavigator.h"
PageNavigator::PageNavigator(QWidget* parent)
    : QWidget(parent)
    , ui(new Ui::PageNavigator)
{
    ui->setupUi(this);
    this->setObjectName(QStringLiteral("PageNavigator"));
    this->goButton_ = ui->gotoButton;
    this->goButton_->setObjectName(QStringLiteral("PageNavigator_goButton"));
    this->prevButton_ = ui->prevButton;
    this->prevButton_->setObjectName(QStringLiteral("PageNavigator_prevButton"));
    this->nextButton_ = ui->nextButton;
    this->nextButton_->setObjectName(QStringLiteral("PageNavigator_nextButton"));
    this->firstButton_ = ui->firstButton;
    this->firstButton_->setObjectName(QStringLiteral("PageNavigator_firstButton"));
    this->lastButton_ = ui->lastButton;
    this->lastButton_->setObjectName(QStringLiteral("PageNavigator_lastButton"));
    this->pageSpinBox_ = ui->pageSpinBox;

    this->pageSpinBox_->setObjectName(QStringLiteral("PageNavigator_pageSpinBox"));
    this->pageSpinBox_->setMinimum(1);
    this->pageInfoLabel_ = ui->pageInfoLabel;
    this->pageInfoLabel_->setObjectName(QStringLiteral("PageNavigator_pageInfoLabel"));

    // 按钮发送信号
    connect(prevButton_, &QPushButton::clicked, this, [this]() {
        emit pageChanged(pageSpinBox_->value() - 1);
    }); // 上一页
    connect(nextButton_, &QPushButton::clicked, this, [this]() {
        emit pageChanged(pageSpinBox_->value() + 1);
    }); // 下一页
    connect(goButton_, &QPushButton::clicked, this, [this]() {
        emit pageChanged(pageSpinBox_->value());
    }); // 转到
    connect(pageSpinBox_, &QSpinBox::returnPressed, this, [this]() {
        emit pageChanged(pageSpinBox_->value());
    }); // 回车转到
    connect(firstButton_, &QPushButton::clicked, this, [this]() { emit pageChanged(1); }); // 第一页
    connect(lastButton_, &QPushButton::clicked, this, [this]() {
        emit pageChanged(pageSpinBox_->maximum());
    }); // 最后一页
}
PageNavigator::~PageNavigator()
{
    delete ui;
}
// 对页码进行校验并设置按钮状态(<=0设置1,>totalPages设置totalPages)
void PageNavigator::checkPage(int& page, int& totalPages)
{
    if (page <= 0)
        page = 1;
    if (totalPages <= 0)
        totalPages = 1;
    if (page > totalPages)
        page = totalPages;

    firstButton_->setEnabled(page != 1);
    prevButton_->setEnabled(page != 1);
    nextButton_->setEnabled(page != totalPages);
    lastButton_->setEnabled(page != totalPages);
}

// 更新分页信息
void PageNavigator::updatePageInfo(int currentPage, int totalPages)
{
    this->checkPage(currentPage, totalPages); // 校验页码并设置按钮状态
    this->pageInfoLabel_->setText(
        QStringLiteral("第%1页/共%2页").arg(currentPage).arg(totalPages));
    this->pageSpinBox_->setValue(currentPage);
    this->pageSpinBox_->setRange(1, totalPages);
}
// 设置加载状态(禁用所有部件)
void PageNavigator::setLoading(bool loading)
{
    this->prevButton_->setEnabled(!loading);
    this->nextButton_->setEnabled(!loading);
    this->goButton_->setEnabled(!loading);
    this->pageSpinBox_->setEnabled(!loading);
    this->firstButton_->setEnabled(!loading);
    this->lastButton_->setEnabled(!loading);
}