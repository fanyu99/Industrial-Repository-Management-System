// ProductPage 产品页:显示产品信息及相关操作按钮和输入框
#pragma once
#include "AppError.h"
#include "Logger.h"
#include "MasterDataService.h"
#include "PageDto.h"
#include "PageNavigator.h"
#include "ProductEditDialog.h"
#include "ProductService.h"
#include "ProductTableModel.h"
#include "qcombobox.h"
#include <QCheckBox>
#include <QComboBox>
#include <QItemSelectionModel>
#include <QLineEdit>
#include <QPushButton>
#include <QString>
#include <QTableView>
#include <QUuid>
#include <optional>
namespace Ui {
class ProductPage;
}
// 设置当前页的状态
enum class ProductPageState {
    Idle, // 空闲
    Loading, // 加载中
    Ready, // 就绪(有数据)
    Error, // 错误
    Empty // 空(无数据)
};

class ProductPage : public QWidget {
    Q_OBJECT
public:
    ProductPage(QWidget* parent = nullptr);
    void init(ProductService* productService,
              MasterDataService* masterDataService,
              ProductTableModel* tableModel); // 初始化
    ProductPage(ProductService* ps, MasterDataService* masterDataService, ProductTableModel* tableModel, QWidget* parent = nullptr);
    ~ProductPage();

    void reloadCurrentPage(); // 重新加载当前页面(在更新数据后调用,刷新页面显示,重新查询 > 乐观刷新)
    void setCurrentUser(const AuthenticatedUser& user); // 设置当前用户
    void clearCurrentUser(); // 清除当前用户
    void setPageState(ProductPageState state); // 设置当前页的状态
    // 当前页状态(供测试/外部观察)
    [[nodiscard]] ProductPageState currentPageState() const noexcept { return currentPageState_; }
    void showOperationError(const AppError& error); // 显示操作错误消息
    void showErrorMessage(const QString& message); // 显示错误消息
    void showInformationMessage(const QString& message); // 显示信息消息
public slots:
    void onCreateClicked(); // 创建产品
    void onEditClicked(); // 编辑产品
    void onSetActiveClicked(); // 设置产品状态(启用/禁用)
    void onSearchClicked(); // 搜索产品
    void onClearClicked(); // 清除搜索条件

    ProductFilter readFilterFromControls() const; // 从控件读取筛选器
    void resetFilterControls(); // 重置筛选器控件
    void loadCategorySearchOptions(); // 加载分类搜索选项
    void setCurrentFilter(const ProductFilter& filter); // 设置当前筛选器
    [[nodiscard]] PageRequest currentPageRequest() const; // 获取当前分页请求参数

private slots:
    void onProductsListed(QUuid opRequestId, const ProductPageResult& result); // 产品列表结果
    void onProductCreated(QUuid opRequestId, const ProductOperationResult& result); // 产品创建结果
    void onProductUpdated(QUuid opRequestId, const ProductOperationResult& result); // 产品更新结果
    void onProductActiveSet(QUuid opRequestId, std::optional<AppError> error); // 产品状态设置结果

private:
    Ui::ProductPage* ui{nullptr};
    void connectProductServiceSignals(); // 连接产品服务的结果信号
    void goToPage(int page); // 翻页(优先命中窗口缓存)
    void fetchCurrentWindow(); // 按对齐块预查询当前页所在窗口
    QUuid productsListedOpRequestId_; // 列表请求的最新操作请求ID
    QUuid productCreatedOpRequestId_; // 创建请求的最新操作请求ID
    QUuid productUpdatedOpRequestId_; // 更新请求的最新操作请求ID
    QUuid productActiveSetOpRequestId_; // 状态设置请求的最新操作请求ID
    bool productActiveSetTarget_ { false }; // 状态设置请求的目标激活状态(用于提示消息)
    QPushButton* createBtn; // 创建产品按钮
    QPushButton* editBtn; // 编辑产品按钮
    QPushButton* setActiveBtn; // 设置产品状态按钮(启用/禁用)
    QPushButton* reloadBtn; // 重新加载按钮
    PageNavigator* pageNavigator_; // 分页导航
    ProductService* productService_; // 产品服务
    MasterDataService* masterDataService_; // 仓库基础数据服务
    ProductTableModel* tableModel_; // 产品表格模型
    std::optional<AuthenticatedUser> currentUser_; // 当前会话的用户
    // 搜索栏
    QLineEdit* keywordLineEdit_; // 搜索关键词输入框
    QComboBox* categoryComboBox_; // 分类下拉选择框
    QCheckBox* activeOnlyCheckBox_; // 仅显示激活状态复选框
    QPushButton* searchBtn_; // 搜索按钮
    QPushButton* clearBtn_; // 清除按钮
    ProductFilter currentFilter_; // 筛选条件
    PageRequest currentRequest_; // 当前分页请求参数

    ProductPageState currentPageState_ { ProductPageState::Idle }; // 当前页的状态
    bool categoryOptionsLoading_ { false }; // 分类选项是否正在加载
    QTableView* tableView_; // 表格视图
    QLabel* emptyLabel_; // 空状态标签
    QItemSelectionModel* selectionModel_; // 选中模型
    // 获取当前选中的产品
    std::optional<ProductListItemDto> selectedProductDto() const;
    void loadProductDialogOptions(ProductEditDialog& dialog, bool activeOnly = true); // 将分类/单位服务加载到产品编辑对话框
    void updateActions(); // 更新操作按钮的状态
    QString errorToTitle(const AppError& error) const; // 将错误映射为标题
    LogContext log_ { Logger::instance(), QStringLiteral("ProductPage") }; // 日志上下文
};
