#include "ProductPage.h"
#include "ui_ProductPage.h"
#include <QAbstractItemModel>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QPointer>
#include <QStringLiteral>
#include <QVBoxLayout>
#include <QWidget>
#include <memory>
ProductPage::ProductPage(QWidget *parent) {}
void ProductPage::init(ProductService *productService,
                       MasterDataService *masterDataService,
                       ProductTableModel *tableModel) {
  ui = new Ui::ProductPage;
  productService_ = productService;
  masterDataService_ = masterDataService;
  tableModel_ = tableModel;

  // 连接产品服务的结果信号
  connectProductServiceSignals();

  ui->setupUi(this);
  setWindowTitle(QStringLiteral("产品页"));
  if (productService_) {
    currentUser_ = productService_->currentUser();
  }
  this->setObjectName(QStringLiteral("ProductPage"));
  emptyLabel_ = ui->ProductPage_emptyLabel;
  tableView_ = ui->ProductPage_tableView;
  tableView_->setModel(tableModel_);
  tableView_->setSelectionBehavior(QAbstractItemView::SelectRows);  // 整行选
  tableView_->setSelectionMode(QAbstractItemView::SingleSelection); // 单选
  tableView_->horizontalHeader()->setStretchLastSection(true);
  tableView_->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Interactive);
  tableView_->setColumnWidth(
      static_cast<int>(ProductTableModel::Column::CodeColumn), 100);
  tableView_->setColumnWidth(
      static_cast<int>(ProductTableModel::Column::NameColumn), 120);
  tableView_->setColumnWidth(
      static_cast<int>(ProductTableModel::Column::CategoryColumn), 80);
  tableView_->setColumnWidth(
      static_cast<int>(ProductTableModel::Column::UnitColumn), 60);
  tableView_->setColumnWidth(
      static_cast<int>(ProductTableModel::Column::SpecificationColumn), 150);
  tableView_->setColumnWidth(
      static_cast<int>(ProductTableModel::Column::SafetyStockColumn), 80);
  tableView_->setColumnWidth(
      static_cast<int>(ProductTableModel::Column::ActiveColumn), 60);
  selectionModel_ = tableView_->selectionModel();
  keywordLineEdit_ = ui->ProductPage_keywordLineEdit;
  categoryComboBox_ = ui->ProductPage_categoryComboBox;
  categoryComboBox_->addItem(QStringLiteral("全部"));
  categoryComboBox_->setPlaceholderText(QStringLiteral("请选择分类"));
  categoryComboBox_->setCurrentIndex(0);
  searchBtn_ = ui->ProductPage_searchBtn;
  clearBtn_ = ui->ProductPage_clearBtn;
  activeOnlyCheckBox_ = ui->ProductPage_activeOnlyCheckBox;
  connect(searchBtn_, &QPushButton::clicked, this,
          &ProductPage::onSearchClicked);
  connect(keywordLineEdit_, &QLineEdit::returnPressed, this,
          &ProductPage::onSearchClicked);
  connect(clearBtn_, &QPushButton::clicked, this, &ProductPage::onClearClicked);

  createBtn = ui->ProductPage_createBtn;
  editBtn = ui->ProductPage_editBtn;
  setActiveBtn = ui->ProductPage_setActiveBtn;
  reloadBtn = ui->ProductPage_reloadBtn;
  pageNavigator_ = ui->ProductPage_pageNavigator;
  // 连接信号槽
  connect(createBtn, &QPushButton::clicked, this,
          &ProductPage::onCreateClicked);
  connect(editBtn, &QPushButton::clicked, this, &ProductPage::onEditClicked);
  connect(setActiveBtn, &QPushButton::clicked, this,
          &ProductPage::onSetActiveClicked);
  connect(reloadBtn, &QPushButton::clicked, this,
          &ProductPage::reloadCurrentPage);
  if (selectionModel_)
    connect(selectionModel_, &QItemSelectionModel::selectionChanged, this,
            [this]() { updateActions(); }); // 根据选中修改按钮状态
  // 转页后重新加载页面
  connect(pageNavigator_, &PageNavigator::pageChanged, this, [this](int page) {
    goToPage(page);
  });

  // 加载分类搜索选项
  loadCategorySearchOptions();

  reloadCurrentPage();
  updateActions();
}

ProductPage::ProductPage(ProductService *ps,
                         MasterDataService *masterDataService,
                         ProductTableModel *tableModel, QWidget *parent)
    : QWidget(parent), ui(new Ui::ProductPage), productService_{ps},
      masterDataService_{masterDataService}, tableModel_{tableModel} {
  // 连接产品服务的结果信号
  connectProductServiceSignals();

  ui->setupUi(this);
  setWindowTitle(QStringLiteral("产品页"));
  if (productService_) {
    currentUser_ = productService_->currentUser();
  }
  this->setObjectName(QStringLiteral("ProductPage"));
  emptyLabel_ = ui->ProductPage_emptyLabel;
  tableView_ = ui->ProductPage_tableView;
  tableView_->setModel(tableModel_);
  tableView_->setSelectionBehavior(QAbstractItemView::SelectRows);  // 整行选
  tableView_->setSelectionMode(QAbstractItemView::SingleSelection); // 单选
  tableView_->horizontalHeader()->setStretchLastSection(true);
  tableView_->horizontalHeader()->setSectionResizeMode(
      QHeaderView::Interactive);
  tableView_->setColumnWidth(
      static_cast<int>(ProductTableModel::Column::CodeColumn), 100);
  tableView_->setColumnWidth(
      static_cast<int>(ProductTableModel::Column::NameColumn), 120);
  tableView_->setColumnWidth(
      static_cast<int>(ProductTableModel::Column::CategoryColumn), 80);
  tableView_->setColumnWidth(
      static_cast<int>(ProductTableModel::Column::UnitColumn), 60);
  tableView_->setColumnWidth(
      static_cast<int>(ProductTableModel::Column::SpecificationColumn), 150);
  tableView_->setColumnWidth(
      static_cast<int>(ProductTableModel::Column::SafetyStockColumn), 80);
  tableView_->setColumnWidth(
      static_cast<int>(ProductTableModel::Column::ActiveColumn), 60);
  selectionModel_ = tableView_->selectionModel();
  keywordLineEdit_ = ui->ProductPage_keywordLineEdit;
  categoryComboBox_ = ui->ProductPage_categoryComboBox;
  categoryComboBox_->addItem(QStringLiteral("全部"));
  categoryComboBox_->setPlaceholderText(QStringLiteral("请选择分类"));
  categoryComboBox_->setCurrentIndex(0);
  searchBtn_ = ui->ProductPage_searchBtn;
  clearBtn_ = ui->ProductPage_clearBtn;
  activeOnlyCheckBox_ = ui->ProductPage_activeOnlyCheckBox;
  connect(searchBtn_, &QPushButton::clicked, this,
          &ProductPage::onSearchClicked);
  connect(keywordLineEdit_, &QLineEdit::returnPressed, this,
          &ProductPage::onSearchClicked);
  connect(clearBtn_, &QPushButton::clicked, this, &ProductPage::onClearClicked);

  createBtn = ui->ProductPage_createBtn;
  editBtn = ui->ProductPage_editBtn;
  setActiveBtn = ui->ProductPage_setActiveBtn;
  reloadBtn = ui->ProductPage_reloadBtn;
  pageNavigator_ = ui->ProductPage_pageNavigator;
  // 连接信号槽
  connect(createBtn, &QPushButton::clicked, this,
          &ProductPage::onCreateClicked);
  connect(editBtn, &QPushButton::clicked, this, &ProductPage::onEditClicked);
  connect(setActiveBtn, &QPushButton::clicked, this,
          &ProductPage::onSetActiveClicked);
  connect(reloadBtn, &QPushButton::clicked, this,
          &ProductPage::reloadCurrentPage);
  if (selectionModel_)
    connect(selectionModel_, &QItemSelectionModel::selectionChanged, this,
            [this]() { updateActions(); }); // 根据选中修改按钮状态
  // 转页后重新加载页面
  connect(pageNavigator_, &PageNavigator::pageChanged, this, [this](int page) {
    goToPage(page);
  });

  // 加载分类搜索选项
  loadCategorySearchOptions();

  reloadCurrentPage();
  updateActions();
}

ProductPage::~ProductPage() { delete ui; }
// 连接产品服务的结果信号
void ProductPage::connectProductServiceSignals() {
  if (!productService_)
    return;
  connect(productService_, &ProductService::productsListed, this,
          &ProductPage::onProductsListed, Qt::UniqueConnection);
  connect(productService_, &ProductService::productCreated, this,
          &ProductPage::onProductCreated, Qt::UniqueConnection);
  connect(productService_, &ProductService::productUpdated, this,
          &ProductPage::onProductUpdated, Qt::UniqueConnection);
  connect(productService_, &ProductService::productActiveSet, this,
          &ProductPage::onProductActiveSet, Qt::UniqueConnection);
}
// 设置当前用户
void ProductPage::setCurrentUser(const AuthenticatedUser &user) {
  this->productService_->setCurrentUser(user);
  this->masterDataService_->setCurrentUser(user);
  currentUser_ = user;
  updateActions();
}
// 清除当前用户
void ProductPage::clearCurrentUser() {
  this->productService_->clearCurrentUser();
  this->masterDataService_->clearCurrentUser();
  currentUser_ = std::nullopt;
  if (tableModel_)
    tableModel_->clear();
  updateActions();
}

// 设置筛选器
void ProductPage::setCurrentFilter(const ProductFilter &filter) {
  currentFilter_ = filter;
  reloadCurrentPage();
}
// 获取当前分页请求参数
PageRequest ProductPage::currentPageRequest() const { return currentRequest_; }
// 将错误映射为标题
QString ProductPage::errorToTitle(const AppError &error) const {
  switch (error.category) {
  case AppErrorCategory::Validation:
    return QStringLiteral("验证错误");
  case AppErrorCategory::Auth:
    return QStringLiteral("认证错误");
  case AppErrorCategory::Permission:
    return QStringLiteral("权限不足");
  case AppErrorCategory::Database: {
    if (error.code == AppErrorCode::RepositoryFailure)
      return QStringLiteral("数据库(repository)错误");
    if (error.code == AppErrorCode::DatabaseFailure)
      return QStringLiteral("数据库(Database)错误");
    return QStringLiteral("数据库错误");
  }
  case AppErrorCategory::System:
    return QStringLiteral("系统错误");
  default:
    return QStringLiteral("未知错误");
  }
}
// 显示操作错误信息
void ProductPage::showOperationError(const AppError &error) {
  if (!error.errorMessage.isEmpty()) {
    if (error.category == AppErrorCategory::Database ||
        error.category == AppErrorCategory::System)
      log_.error(QStringLiteral("操作错误: %1").arg(error.errorMessage));
    else
      log_.warning(QStringLiteral("操作错误: %1").arg(error.errorMessage));
    QMessageBox::warning(this,
                         QStringLiteral("ProductPage: ") + errorToTitle(error),
                         error.errorMessage);
  }
}
// 显示错误消息
void ProductPage::showErrorMessage(const QString &message) {
  if (!message.isEmpty()) {
    log_.warning(QStringLiteral("错误提示: %1").arg(message));
    QMessageBox::warning(this, QStringLiteral("ProductPage: 错误"), message);
  }
}
// 显示信息消息
void ProductPage::showInformationMessage(const QString &message) {
  if (!message.isEmpty())
    QMessageBox::information(this, QStringLiteral("ProductPage: 信息"),
                             message);
}
// 设置当前页的状态,并显示消息
void ProductPage::setPageState(ProductPageState state) {
  currentPageState_ = state;
  if (pageNavigator_)
    pageNavigator_->setLoading(currentPageState_ == ProductPageState::Loading);
  if (emptyLabel_)
    emptyLabel_->setVisible(currentPageState_ == ProductPageState::Empty);
  updateActions(); // 更新按钮状态
}
// 翻页(优先命中模型窗口缓存,未命中再按块预查询)
void ProductPage::goToPage(int page) {
  currentRequest_.page = qMax(1, page);
  if (tableModel_ && tableModel_->switchToPage(currentRequest_.page)) {
    setPageState(tableModel_->rowCount() == 0 ? ProductPageState::Empty
                                              : ProductPageState::Ready);
    if (pageNavigator_)
      pageNavigator_->updatePageInfo(tableModel_->page(),
                                     tableModel_->totalPages());
    return;
  }
  fetchCurrentWindow();
}
// 重新加载当前页面(强制失效缓存并重新查询)
void ProductPage::reloadCurrentPage() {
  if (tableModel_)
    tableModel_->invalidateCache();
  fetchCurrentWindow();
}
// 按对齐块预查询当前页所在窗口(以最新的请求为主)
void ProductPage::fetchCurrentWindow() {
  const QUuid opRequestId =
      (productsListedOpRequestId_ = QUuid::createUuid()); // 当前请求的操作ID
  if (!productService_) {
    setPageState(ProductPageState::Error);
    showErrorMessage(QStringLiteral("产品服务不可用"));
    return;
  }
  if (!tableModel_) {
    setPageState(ProductPageState::Error);
    showErrorMessage(QStringLiteral("表格模型不可用"));
    return;
  }
  setPageState(ProductPageState::Loading);

  const PageRequest blockRequest =
      PagedWindowCache<ProductListItemDto>::makeBlockRequest(
          currentRequest_.page, currentRequest_.pageSize);
  productService_->listProducts(currentFilter_, blockRequest, opRequestId);
}
// 获取当前选中的产品DTO
std::optional<ProductListItemDto> ProductPage::selectedProductDto() const {
  if (!tableView_) {
    return std::nullopt;
  }
  if (!tableModel_) {
    return std::nullopt;
  }
  if (!selectionModel_) {
    return std::nullopt;
  }
  const QModelIndexList selectedRows = selectionModel_->selectedRows();
  if (selectedRows.isEmpty()) {
    return std::nullopt;
  }
  const int row = selectedRows.first().row();
  const ProductListItemDto product = tableModel_->itemAt(row);
  if (product.id == 0)
    return std::nullopt;
  return product;
}
// 将分类/单位服务加载到产品编辑对话框
void ProductPage::loadProductDialogOptions(ProductEditDialog &dialog,
                                           bool activeOnly) {
  if (!masterDataService_) {
    showErrorMessage(QStringLiteral("基础数据(分类/单位)服务不可用"));
    return;
  }
  // 设置加载中,禁用分类/单位,等待加载完成

  auto pending = std::make_shared<int>(2);                 // 待完成
  auto failed = std::make_shared<bool>(false);             // 失败
  const quint64 reloadId = dialog.beginMasterDataReload(); // 序列号
  QPointer<ProductEditDialog> dialogPtr(&dialog);
  // 完成一个加载任务
  auto finishOne = [this, dialogPtr, pending, failed, reloadId]() {
    // 以最新的序列号为准
    if (!dialogPtr || !dialogPtr->isCurrentMasterDataReload(reloadId))
      return;
    --(*pending);
    if (*pending != 0)
      return;
    if (*failed) {
      dialogPtr->finishMasterDataReload(reloadId, false);
      showErrorMessage(QStringLiteral("基础数据(分类/单位)加载失败!请重试"));
      return;
    }
    dialogPtr->setOptionsLoading(false);
    dialogPtr->finishMasterDataReload(reloadId, true);
  };
  // 分类/单位结果信号连接到对话框,对话框销毁时自动断开
  const QUuid categoriesOpRequestId = QUuid::createUuid();
  const QUuid unitsOpRequestId = QUuid::createUuid();
  connect(masterDataService_, &MasterDataService::categoriesListed, &dialog,
          [this, dialogPtr, failed, finishOne,
           categoriesOpRequestId](QUuid id, const CategoryListResult &result) {
            if (id != categoriesOpRequestId)
              return;
            if (!dialogPtr)
              return;
            if (!result.success) {
              *failed = true;
              finishOne();
              return;
            }
            QString errorMessage;
            for (const auto &category : result.categories.value()) {
              if (!dialogPtr->addCategory(category.name, category.id,
                                          errorMessage)) {
                *failed = true;
                break;
              }
            }
            finishOne();
          });
  connect(masterDataService_, &MasterDataService::unitsListed, &dialog,
          [this, dialogPtr, failed, finishOne,
           unitsOpRequestId](QUuid id, const UnitListResult &result) {
            if (id != unitsOpRequestId)
              return;
            if (!dialogPtr)
              return;
            if (!result.success) {
              *failed = true;
              finishOne();
              return;
            }
            QString errorMessage;
            for (const auto &unit : result.units.value()) {
              if (!dialogPtr->addUnit(unit.name, unit.id, errorMessage)) {
                *failed = true;
                break;
              }
            }
            finishOne();
          });
  // 加载分类/单位
  masterDataService_->listCategories(activeOnly, categoriesOpRequestId);
  masterDataService_->listUnits(activeOnly, unitsOpRequestId);
}
// 槽函数

// 创建产品
void ProductPage::onCreateClicked() {
  // 校验Dialog是否可用
  if (!productService_) {
    showErrorMessage(QStringLiteral("产品服务不可用!"));
    return;
  }
  if (!tableModel_) {
    showErrorMessage(QStringLiteral("表格模型不可用!"));
    return;
  }
  // 校验权限
  if (!productService_->hasPermission(Permission::CreateProducts)) {
    showOperationError(AppError::permissionDenied());
    return;
  }
  ProductEditDialog dialog(ProductEditMode::Create, this);
  connect(&dialog, &ProductEditDialog::masterdataActiveOnlyChanged, &dialog,
          [this, &dialog](bool activeOnly) {
            loadProductDialogOptions(dialog, activeOnly);
          });
  // 从分类/单位服务中加载
  loadProductDialogOptions(dialog, dialog.isMasterdataActiveOnly());
  if (dialog.exec() != QDialog::Accepted)
    return;
  // 校验输入
  QString errorMessage;
  if (!dialog.validateInput(errorMessage)) {
    showErrorMessage(errorMessage);
    return;
  }
  const CreateProductRequest request = dialog.createRequest(); // 创建产品请求
  // 创建产品
  Product product;
  product.id = 0;
  product.code = request.code;
  product.name = request.name;
  product.categoryId = request.categoryId;
  product.unitId = request.unitId;
  product.specification = request.specification;
  product.safetyStock = request.safetyStock;
  product.active = request.active;
  // 创建
  setPageState(ProductPageState::Loading);
  const QUuid opRequestId =
      (productCreatedOpRequestId_ = QUuid::createUuid()); // 当前请求的操作ID
  productService_->createProduct(product, opRequestId);
}
// 更新产品
void ProductPage::onEditClicked() {
  // 校验Dialog是否可用
  if (!productService_) {
    showErrorMessage(QStringLiteral("产品服务不可用!"));
    return;
  }
  if (!tableModel_) {
    showErrorMessage(QStringLiteral("表格模型不可用!"));
    return;
  }
  // 校验权限
  if (!productService_->hasPermission(Permission::EditProducts)) {
    showOperationError(AppError::permissionDenied());
    return;
  }
  // 校验当前的选中
  if (!selectionModel_) {
    showErrorMessage(QStringLiteral("选择模型不可用!"));
    return;
  }
  if (!tableView_) {
    showErrorMessage(QStringLiteral("表格视图不可用!"));
    return;
  }
  std::optional<ProductListItemDto> productDto = selectedProductDto();
  if (!productDto.has_value()) {
    showInformationMessage(QStringLiteral("请选择要编辑的产品!"));
    return;
  }
  // 设置产品信息

  ProductEditDialog dialog(ProductEditMode::Edit, this);

  dialog.setProduct(
      productDto.value()); // 先进行设置产品,使分类/单位能够正确回显
  connect(&dialog, &ProductEditDialog::masterdataActiveOnlyChanged, &dialog,
          [this, &dialog](bool activeOnly) {
            loadProductDialogOptions(dialog, activeOnly);
          }); // 信号槽: 激活状态改变,重新加载分类/单位
  // 加载分类/单位
  loadProductDialogOptions(dialog, dialog.isMasterdataActiveOnly());
  if (dialog.exec() != QDialog::Accepted)
    return;

  // 校验输入
  QString errorMessage;
  if (!dialog.validateInput(errorMessage)) {
    showErrorMessage(errorMessage);
    return;
  }
  const UpdateProductRequest request = dialog.updateRequest(); // 更新产品请求
  // 更新产品
  Product product;
  product.id = request.id;
  product.code = request.code;
  product.name = request.name;
  product.categoryId = request.categoryId;
  product.unitId = request.unitId;
  product.specification = request.specification;
  product.safetyStock = request.safetyStock;
  product.active = request.active;
  // 更新
  setPageState(ProductPageState::Loading);
  const QUuid opRequestId =
      (productUpdatedOpRequestId_ = QUuid::createUuid()); // 当前请求的操作ID
  productService_->updateProduct(product, opRequestId);
}
// 设置产品状态
void ProductPage::onSetActiveClicked() {
  if (!productService_) {
    showErrorMessage(QStringLiteral("产品服务不可用!"));
    return;
  }
  if (!tableModel_) {
    showErrorMessage(QStringLiteral("表格模型不可用!"));
    return;
  }
  if (!productService_->hasPermission(Permission::DisableProducts)) {
    showOperationError(AppError::permissionDenied());
    return;
  }
  if (!tableView_) {
    showErrorMessage(QStringLiteral("表格视图不可用!"));
    return;
  }
  if (!selectionModel_) {
    showErrorMessage(QStringLiteral("选择模型不可用!"));
    return;
  }
  std::optional<ProductListItemDto> productDto = selectedProductDto();
  if (!productDto.has_value()) {
    showInformationMessage(QStringLiteral("请选择要设置状态的产品!"));
    return;
  }
  // 使用弹窗进行设置状态
  const bool oppositeActive = !productDto->active;
  const auto answer =
      QMessageBox::question(this, QStringLiteral("确认操作"),
                            oppositeActive ? QStringLiteral("确认启用产品吗?")
                                           : QStringLiteral("确认禁用产品吗?"));
  if (answer != QMessageBox::Yes) {
    return;
  }
  // 设置产品状态
  setPageState(ProductPageState::Loading);
  productActiveSetTarget_ = oppositeActive;
  const QUuid opRequestId =
      (productActiveSetOpRequestId_ = QUuid::createUuid()); // 当前请求的操作ID
  productService_->setProductActive(productDto->id, oppositeActive, opRequestId);
}
// 产品列表结果
void ProductPage::onProductsListed(QUuid opRequestId,
                                   const ProductPageResult &result) {
  // 检查是否是最新的请求
  if (opRequestId != productsListedOpRequestId_)
    return;
  // 如果失败,更改状态并显示错误
  if (!result.success) {
    setPageState(ProductPageState::Error);
    if (result.error.has_value())
      showOperationError(result.error.value());
    else
      showErrorMessage(QStringLiteral("未知错误!"));
    return;
  }
  // 设置预查询窗口并定位到目标页
  tableModel_->setWindow(result.page, currentRequest_.page,
                         currentRequest_.pageSize);
  if (tableModel_->rowCount() == 0) {
    setPageState(ProductPageState::Empty);
    pageNavigator_->updatePageInfo(tableModel_->page(),
                                   tableModel_->totalPages());
    return;
  }
  setPageState(ProductPageState::Ready);
  pageNavigator_->updatePageInfo(tableModel_->page(),
                                 tableModel_->totalPages());
}
// 产品创建结果
void ProductPage::onProductCreated(QUuid opRequestId,
                                   const ProductOperationResult &result) {
  // 检查是否是最新的请求
  if (opRequestId != productCreatedOpRequestId_)
    return;
  if (!result.success) {
    setPageState(ProductPageState::Error);
    if (result.error.has_value())
      showOperationError(result.error.value());
    else
      showErrorMessage(QStringLiteral("未知错误!"));
    return;
  }
  showInformationMessage(QStringLiteral("创建产品成功!"));
  reloadCurrentPage(); // 重新加载
}
// 产品更新结果
void ProductPage::onProductUpdated(QUuid opRequestId,
                                   const ProductOperationResult &result) {
  // 检查是否是最新的请求
  if (opRequestId != productUpdatedOpRequestId_)
    return;
  if (!result.success) {
    setPageState(ProductPageState::Error);
    if (result.error.has_value())
      showOperationError(result.error.value());
    else
      showErrorMessage(QStringLiteral("未知错误!"));
    return;
  }
  showInformationMessage(QStringLiteral("更新产品成功!"));
  reloadCurrentPage(); // 重新加载
}
// 产品状态设置结果
void ProductPage::onProductActiveSet(QUuid opRequestId,
                                     std::optional<AppError> error) {
  // 检查是否是最新的请求
  if (opRequestId != productActiveSetOpRequestId_)
    return;
  if (error.has_value()) {
    setPageState(ProductPageState::Error);
    showOperationError(error.value());
    return;
  }
  showInformationMessage(productActiveSetTarget_
                             ? QStringLiteral("启用产品成功!")
                             : QStringLiteral("禁用产品成功!"));
  reloadCurrentPage(); // 重新加载
}
// 更新操作按钮的状态
void ProductPage::updateActions() {
  const bool loading =
      currentPageState_ == ProductPageState::Loading || categoryOptionsLoading_;
  bool isError = (currentPageState_ == ProductPageState::Error);
  bool hasSelection = selectedProductDto().has_value();
  bool canCreate = productService_ &&
                   productService_->hasPermission(Permission::CreateProducts);
  bool canEdit = productService_ &&
                 productService_->hasPermission(Permission::EditProducts);
  bool canDisable = productService_ &&
                    productService_->hasPermission(Permission::DisableProducts);
  // 设置按钮的状态
  if (tableView_)
    tableView_->setEnabled(!loading && !isError);
  if (createBtn)
    createBtn->setEnabled(!loading && canCreate);
  if (reloadBtn)
    reloadBtn->setEnabled(!loading);
  if (editBtn)
    editBtn->setEnabled(!loading && hasSelection && canEdit &&
                        currentPageState_ == ProductPageState::Ready);
  if (setActiveBtn)
    setActiveBtn->setEnabled(!loading && hasSelection && canDisable &&
                             currentPageState_ == ProductPageState::Ready);

  // 设置搜索栏控件状态
  if (keywordLineEdit_)
    keywordLineEdit_->setEnabled(!loading);
  if (categoryComboBox_)
    categoryComboBox_->setEnabled(!loading);
  if (activeOnlyCheckBox_)
    activeOnlyCheckBox_->setEnabled(!loading);
  if (searchBtn_)
    searchBtn_->setEnabled(!loading);
  if (clearBtn_)
    clearBtn_->setEnabled(!loading);
}

// 从控件读取筛选器
ProductFilter ProductPage::readFilterFromControls() const {
  ProductFilter filter;
  if (!keywordLineEdit_ || !categoryComboBox_)
    return filter;

  // 关键字（编号/名称/规格）
  filter.keyword = keywordLineEdit_->text().trimmed();

  // 分类
  const QVariant categoryData = categoryComboBox_->currentData();
  bool ok = false;
  const quint32 categoryId = categoryData.toUInt(&ok);
  if (ok && categoryId > 0)
    filter.categoryId = categoryId;

  // 激活状态（仅显示启用的产品）
  if (activeOnlyCheckBox_ && activeOnlyCheckBox_->isChecked()) {
    filter.active = true;
  } else {
    filter.active = std::nullopt; // 不筛选，显示所有状态的产品
  }

  return filter;
}

// 重置筛选器控件
void ProductPage::resetFilterControls() {
  if (keywordLineEdit_)
    keywordLineEdit_->clear();
  if (categoryComboBox_)
    categoryComboBox_->setCurrentIndex(0);
  if (activeOnlyCheckBox_)
    activeOnlyCheckBox_->setChecked(false); // 重置为不勾选（显示所有产品）
}

// 搜索
void ProductPage::onSearchClicked() {
  currentFilter_ = readFilterFromControls();
  currentRequest_.page = 1;
  reloadCurrentPage();
}

// 清除搜索
void ProductPage::onClearClicked() {
  resetFilterControls();
  currentFilter_ = {};
  currentRequest_.page = 1;
  reloadCurrentPage();
}

// 加载分类搜索选项
void ProductPage::loadCategorySearchOptions() {
  if (!masterDataService_) {
    showErrorMessage(QStringLiteral("基础数据服务不可用"));
    return;
  }
  if (!categoryComboBox_)
    return;

  categoryOptionsLoading_ = true;
  updateActions();

  // 移除除了"全部"的所有选项
  while (categoryComboBox_->count() > 1) {
    categoryComboBox_->removeItem(1);
  }

  // 加载分类（包括停用的分类，因为搜索时可能需要查看停用分类的产品）
  // 结果由categoriesListed信号返回,以page为接收者,页面销毁自动断开
  const QUuid opRequestId = QUuid::createUuid();
  connect(masterDataService_, &MasterDataService::categoriesListed, this,
          [this, opRequestId](QUuid id, const CategoryListResult &result) {
            if (id != opRequestId)
              return;
            if (!result.success) {
              showErrorMessage(QStringLiteral("加载分类数据失败"));
              categoryOptionsLoading_ = false;
              updateActions();
              return;
            }
            if (!result.categories.has_value()) {
              showErrorMessage(QStringLiteral("未返回有效分类数据"));
              categoryOptionsLoading_ = false;
              updateActions();
              return;
            }

            if (!categoryComboBox_) {
              categoryOptionsLoading_ = false;
              updateActions();
              return;
            }

            // 添加分类选项
            for (const auto &category : result.categories.value()) {
              const QString categoryName = category.name;
              const quint32 categoryId = category.id;
              if (categoryId == 0)
                continue;
              if (categoryName.trimmed().isEmpty())
                continue;
              categoryComboBox_->addItem(categoryName, categoryId);
            }

            categoryOptionsLoading_ = false;
            updateActions();
          });
  masterDataService_->listCategories(false, opRequestId);
}
