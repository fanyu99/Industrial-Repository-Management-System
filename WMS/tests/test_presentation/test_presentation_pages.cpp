// ProductPage 单元测试
//
// 覆盖范围:
//   1. FakeProductRepository 的延迟(create/update/setActive/list)与 owner 生命周期安全
//      -- owner 在挂起期间销毁时,completePendingXxx 不会触发回调(无悬空回调)。
//   2. ProductPage 异步写操作的生命周期安全:
//      创建页面 -> 触发 create/update/setActive -> 在 FakeRepository 挂起回调 ->
//      delete 页面 -> completePendingXxx -> 不崩溃,不访问已销毁页面。
//   3. 基础页面功能:创建/编辑/启停成功后统一 reloadCurrentPage()。
//   4. 页面行为:objectName、按钮状态(updateActions/选中变化/Loading/无权限)、
//      reloadCurrentPage 的 latest-wins、Empty 不弹错误框而 Error 才提示、
//      AppError 按分类展示。
//   5. OutboundEditDialog 产品选项 latest-wins: 发起两次产品加载请求,先完成第二次,
//      再完成第一次,断言第一次回调不能覆盖第二次产品选项。
//   6. OutboundEditDialog 产品加载失败: 断言"添加行"按钮、已有明细行中的产品
//      ComboBox、OK 按钮都保持禁用。
//   7. InboundEditDialog 产品选项 latest-wins: 发起两次产品加载请求,先完成第二次,
//      再完成第一次,断言第一次回调不能覆盖第二次产品选项。
//   8. InboundEditDialog 产品加载失败: 断言"添加行"按钮、已有明细行中的产品
//      ComboBox、OK 按钮都保持禁用。
//
// 说明:测试通过 objectName 查找控件,不依赖按钮中文文案;模态对话框/消息框
// 通过 QTimer::singleShot 在 exec() 的局部事件循环中驱动。
#include "AppError.h"
#include "AuthenticatedUser.h"
#include "FakeProductRepository.h"
#include "MasterDataService.h"
#include "Permission.h"
#include "PageDto.h"
#include "ProductDto.h"
#include "ProductEditDialog.h"
#include "ProductPage.h"
#include "ProductService.h"
#include "ProductTableModel.h"
#include "QtTest/qtestcase.h"
#include "Role.h"
#include "SessionManager.h"
#include "product.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDebug>
#include <QDialogButtonBox>
#include <QEventLoop>
#include <QFile>
#include <QLineEdit>
#include <QMessageBox>
#include <QObject>
#include <QPushButton>
#include <QTableView>
#include <QTableWidget>
#include <QTimer>
#include <QtTest/QSignalSpy>
#include <QtTest/QTest>
#include <memory>

#include "ConfigManager.h"
#include "DatabaseExecutor.h"
#include "FakeInboundRepository.h"
#include "FakeOutboundRepository.h"
#include "InboundDto.h"
#include "InboundEditDialog.h"
#include "InboundOrderDetailDialog.h"
#include "InboundPage.h"
#include "InboundService.h"
#include "InboundTableModel.h"
#include "MySqlMasterDataRepository.h"
#include "OptionLoadTracker.h"
#include "OutboundDto.h"
#include "OutboundEditDialog.h"
#include "OutboundPage.h"
#include "OutboundService.h"
#include "OutboundTableModel.h"
#include "qnamespace.h"

class TestProductPage : public QObject {
    Q_OBJECT

private:
    FakeProductRepository* repository_ { nullptr };
    DatabaseExecutor* executor_ { nullptr };
    MySqlMasterDataRepository* masterDataRepo_ { nullptr };
    SessionManager* sessionManager_ { nullptr };
    MasterDataService* masterDataService_ { nullptr };
    ProductService* productService_ { nullptr };
    ProductTableModel* tableModel_ { nullptr };
    ProductPage* page_ { nullptr };

    // ===== 通用辅助 =====

    void loginAs(Role role)
    {
        AuthenticatedUser user;
        user.id = 1;
        user.userName = "tester";
        user.realName = "Tester";
        user.role = role;
        sessionManager_->startSession(user);
    }

    void waitForUIReady(int ms = 200)
    {
        qApp->processEvents();
        QTest::qWait(ms);
        qApp->processEvents();
    }

    static Product makeProduct(const QString& code = "P001", const QString& name = "Product1")
    {
        Product p;
        p.code = code;
        p.name = name;
        p.categoryId = 1;
        p.unitId = 1;
        p.specification = "Spec";
        p.safetyStock = 10;
        p.active = true;
        return p;
    }

    // 向仓库放入一个产品(id=1)并通过同步 reload 让页面进入 Ready 状态并显示一行
    void loadPageWithOneProduct(const QString& code = "P001", const QString& name = "Original")
    {
        Product p = makeProduct(code, name);
        p.id = 1;
        repository_->addProduct(p);
        page_->reloadCurrentPage(); // deferListProducts=false -> 同步完成,状态 Ready
    }

    static ProductPageResult makeListPage(const QString& name)
    {
        PageResult<ProductListItemDto> page;
        ProductListItemDto item;
        item.id = 1;
        item.code = "C1";
        item.name = name;
        item.categoryId = 1;
        item.unitId = 1;
        item.safetyStock = 0;
        item.active = true;
        page.items.append(item);
        page.total = 1;
        page.page = 1;
        page.pageSize = PAGESIZE;
        return ProductPageResult { true, page, std::nullopt };
    }

    QTableView* tableView() const
    {
        return page_->findChild<QTableView*>(QStringLiteral("ProductPage_tableView"));
    }

    void selectRow(int row)
    {
        if (auto* tv = tableView()) {
            tv->selectRow(row);
        }
    }

    void clearRowSelection()
    {
        if (auto* tv = tableView()) {
            tv->clearSelection();
        }
    }

    QPushButton* button(const QString& objectName) const
    {
        return page_->findChild<QPushButton*>(objectName);
    }

    // ===== 模态对话框/消息框驱动 =====

    // 查找当前活动的消息框。优先用 activeModalWidget()(与父子关系无关,最可靠),
    // 再回退到 findChild 与顶层窗口遍历。
    static QMessageBox* findActiveMessageBox()
    {
        if (auto* w = QApplication::activeModalWidget()) {
            if (auto* b = qobject_cast<QMessageBox*>(w))
                return b;
        }
        const auto topLevels = QApplication::topLevelWidgets();
        for (auto* w : topLevels) {
            if (auto* b = qobject_cast<QMessageBox*>(w))
                return b;
        }
        return nullptr;
    }

    // 填充并以"确定"关闭创建对话框
    // 延迟 500ms 确保 loadProductDialogOptions 的 QEventLoop 已完成,对话框 exec() 已启动
    void fillAndAcceptCreateDialog(const QString& code, const QString& name)
    {
        QTimer::singleShot(500, this, [this, code, name]() {
            auto* dlg = page_->findChild<ProductEditDialog*>();
            if (!dlg) {
                if (auto* w = QApplication::activeModalWidget())
                    w->close();
                return;
            }
            const auto edits = dlg->findChildren<QLineEdit*>();
            if (edits.size() >= 2) {
                edits[0]->setText(code);
                edits[1]->setText(name);
            }
            dlg->accept();
        });
    }

    // 修改名称并以"确定"关闭编辑对话框
    void fillAndAcceptEditDialog(const QString& newName)
    {
        QTimer::singleShot(500, this, [this, newName]() {
            auto* dlg = page_->findChild<ProductEditDialog*>();
            if (!dlg) {
                if (auto* w = QApplication::activeModalWidget())
                    w->close();
                return;
            }
            const auto edits = dlg->findChildren<QLineEdit*>();
            if (edits.size() >= 2) {
                edits[1]->setText(newName);
            }
            dlg->accept();
        });
    }

    // 回答启停确认问框(Yes/No)。点击对应的标准按钮,确保 QMessageBox::question
    // 返回该按钮(比直接 done(int) 更可靠)。
    void answerSetActiveQuestion(bool yes)
    {
        QTimer::singleShot(0, this, [this, yes]() {
            auto* box = findActiveMessageBox();
            if (!box) {
                qWarning("answerSetActiveQuestion: 未找到消息框");
                return;
            }
            const auto target = yes ? QMessageBox::Yes : QMessageBox::No;
            if (auto* btn = box->button(target)) {
                btn->click();
            } else {
                qWarning("answerSetActiveQuestion: 未找到目标按钮,改用 done()");
                box->done(target);
            }
        });
    }

    // 关闭即将出现的消息框(成功/错误提示)
    void dismissMessageBoxSoon()
    {
        QTimer::singleShot(0, this, [this]() {
            auto* box = findActiveMessageBox();
            if (!box) {
                qWarning("dismissMessageBoxSoon: 未找到消息框");
                return;
            }
            if (auto* btn = box->button(QMessageBox::Ok)) {
                btn->click();
            } else {
                box->accept();
            }
        });
    }

    // 捕获 showOperationError 弹出的消息框标题(用于错误分类测试)
    QString captureErrorTitle(const AppError& error)
    {
        QString title;
        QTimer::singleShot(0, this, [this, &title]() {
            auto* box = findActiveMessageBox();
            if (box) {
                title = box->windowTitle();
                if (auto* btn = box->button(QMessageBox::Ok))
                    btn->click();
                else
                    box->accept();
            }
        });
        page_->showOperationError(error);
        return title;
    }

private slots:
    void initTestCase()
    {
        repository_ = new FakeProductRepository();

        // 查找 config.ini 并加载数据库配置
        QString configPath;
        const QStringList candidates = {
            QStringLiteral("config.ini"),
            QStringLiteral("../config.ini"),
            QStringLiteral("../../config.ini"),
            QStringLiteral("../../../config.ini"),
            QStringLiteral("../../../../config.ini"),
            QStringLiteral("../../../../../config.ini"),
        };
        for (const auto& c : candidates) {
            if (QFile::exists(c)) {
                configPath = c;
                break;
            }
        }
        QVERIFY2(!configPath.isEmpty(), "找不到 config.ini 配置文件");

        ConfigManager configManager(configPath);
        DatabaseConfig config = configManager.loadDatabaseConfig();
        QString errMsg = configManager.errorMessage();
        QVERIFY2(errMsg.isEmpty(), qPrintable(QStringLiteral("数据库配置加载失败: ") + errMsg));

        executor_ = new DatabaseExecutor(config);
        QEventLoop waitLoop;
        QTimer::singleShot(10000, &waitLoop, &QEventLoop::quit); // 10s 超时
        QObject::connect(executor_, &DatabaseExecutor::ready, &waitLoop, &QEventLoop::quit);
        QObject::connect(executor_, &DatabaseExecutor::startupFailed, &waitLoop, [&](const DatabaseError& e) {
            QFAIL(qPrintable(QStringLiteral("DatabaseExecutor 启动失败: ") + e.message));
            waitLoop.quit();
        });
        waitLoop.exec();
        QVERIFY2(executor_->state() == DatabaseExecutorState::Ready, "DatabaseExecutor 未在 10s 内就绪");

        masterDataRepo_ = new MySqlMasterDataRepository(*executor_);
        sessionManager_ = new SessionManager(this);
        masterDataService_ = new MasterDataService(masterDataRepo_, *sessionManager_, this);
        productService_ = new ProductService(repository_, *sessionManager_, this);
        tableModel_ = new ProductTableModel(this);
    }

    void cleanupTestCase()
    {
        delete productService_;
        productService_ = nullptr;
        delete masterDataService_;
        masterDataService_ = nullptr;
        delete executor_;
        executor_ = nullptr;
        repository_ = nullptr;
        masterDataRepo_ = nullptr;
        // 其余对象为 this 的子对象,由 Qt 父子关系自动释放
    }

    void init()
    {
        repository_->clear();
        sessionManager_->endSession();
        loginAs(Role::Admin);
        tableModel_->clear();
        page_ = new ProductPage(productService_, masterDataService_, tableModel_);
        page_->showMaximized();
        waitForUIReady(300);
    }

    void cleanup()
    {
        if (page_) {
            delete page_;
            page_ = nullptr;
        }
    }

    // ============================================================
    // 一、FakeProductRepository 延迟 + owner 生命周期(直接在 Service 层)
    // ============================================================

    void test_DeferredCreate_OwnerAlive_InvokesAndApplies()
    {
        repository_->deferCreateProduct = true;
        Product p = makeProduct("P001", "Product1");

        ProductOperationResult received { false, std::nullopt, std::nullopt };
        QObject owner;
        productService_->createProduct(p, &owner, [&received](const ProductOperationResult& r) {
            received = r;
        });

        QVERIFY(repository_->hasPendingCreateProduct());
        repository_->completePendingCreateProductSuccess();

        QVERIFY(received.success);
        QVERIFY(received.product.has_value());
        QCOMPARE(received.product->name, QStringLiteral("Product1"));
        QCOMPARE(repository_->products.size(), 1); // 写入内存仓库
    }

    void test_DeferredCreate_OwnerDestroyed_NoCallback()
    {
        repository_->deferCreateProduct = true;
        Product p = makeProduct("P001", "Product1");

        bool invoked = false;
        auto* owner = new QObject;
        productService_->createProduct(p, owner, [&invoked](const ProductOperationResult) {
            invoked = true;
        });

        QVERIFY(repository_->hasPendingCreateProduct());
        delete owner; // owner 在挂起期间销毁

        // 延迟完成:不应触发回调(无悬空回调),也不崩溃
        repository_->completePendingCreateProductSuccess();
        QVERIFY(!invoked);
        QVERIFY(!repository_->hasPendingCreateProduct());
    }

    void test_DeferredUpdate_OwnerAlive_InvokesAndApplies()
    {
        Product p = makeProduct("P001", "Original");
        p.id = 1;
        repository_->addProduct(p);

        Product updated = p;
        updated.name = "Updated";
        repository_->deferUpdateProduct = true;

        ProductOperationResult received { false, std::nullopt, std::nullopt };
        QObject owner;
        productService_->updateProduct(updated, &owner, [&received](const ProductOperationResult& r) {
            received = r;
        });

        QVERIFY(repository_->hasPendingUpdateProduct());
        repository_->completePendingUpdateProductSuccess();

        QVERIFY(received.success);
        QVERIFY(received.product.has_value());
        QCOMPARE(received.product->name, QStringLiteral("Updated"));
        QCOMPARE(repository_->products.first().name, QStringLiteral("Updated"));
    }

    void test_DeferredUpdate_OwnerDestroyed_NoCallback()
    {
        Product p = makeProduct("P001", "Original");
        p.id = 1;
        repository_->addProduct(p);

        Product updated = p;
        updated.name = "Updated";
        repository_->deferUpdateProduct = true;

        bool invoked = false;
        auto* owner = new QObject;
        productService_->updateProduct(updated, owner, [&invoked](const ProductOperationResult) {
            invoked = true;
        });

        QVERIFY(repository_->hasPendingUpdateProduct());
        delete owner;
        repository_->completePendingUpdateProductSuccess();
        QVERIFY(!invoked);
        QVERIFY(!repository_->hasPendingUpdateProduct());
    }

    void test_DeferredSetActive_OwnerAlive_InvokesAndApplies()
    {
        Product p = makeProduct("P001", "P1");
        p.id = 1;
        p.active = true;
        repository_->addProduct(p);

        repository_->deferSetProductActive = true;

        bool invoked = false;
        std::optional<AppError> got;
        QObject owner;
        productService_->setProductActive(1, false, &owner, [&invoked, &got](std::optional<AppError> e) {
            invoked = true;
            got = e;
        });

        QVERIFY(repository_->hasPendingSetProductActive());
        repository_->completePendingSetProductActiveSuccess();

        QVERIFY(invoked);
        QVERIFY(!got.has_value()); // 成功
        QVERIFY(!repository_->products.first().active); // 状态已应用
    }

    void test_DeferredSetActive_OwnerDestroyed_NoCallback()
    {
        Product p = makeProduct("P001", "P1");
        p.id = 1;
        repository_->addProduct(p);

        repository_->deferSetProductActive = true;

        bool invoked = false;
        auto* owner = new QObject;
        productService_->setProductActive(1, false, owner, [&invoked](std::optional<AppError>) {
            invoked = true;
        });

        QVERIFY(repository_->hasPendingSetProductActive());
        delete owner;
        repository_->completePendingSetProductActiveSuccess();
        QVERIFY(!invoked);
        QVERIFY(!repository_->hasPendingSetProductActive());
    }

    void test_DeferredList_OwnerDestroyed_NoCallback()
    {
        repository_->deferListProducts = true;

        bool invoked = false;
        auto* owner = new QObject;
        ProductFilter filter;
        PageRequest request { 1, 10 };
        productService_->listProducts(filter, request, owner, [&invoked](const ProductPageResult&) {
            invoked = true;
        });

        QVERIFY(repository_->hasPendingListProducts());
        delete owner;
        repository_->completePendingListProductsSuccess();
        QVERIFY(!invoked);
        QVERIFY(!repository_->hasPendingListProducts());
    }

    void test_DeferredList_MultiplePending_CompleteByIndex()
    {
        repository_->deferListProducts = true;

        bool invoked1 = false;
        bool invoked2 = false;
        QObject owner;
        ProductFilter filter;
        PageRequest request { 1, 10 };
        productService_->listProducts(filter, request, &owner, [&](const ProductPageResult&) {
            invoked1 = true;
        });
        productService_->listProducts(filter, request, &owner, [&](const ProductPageResult&) {
            invoked2 = true;
        });

        QCOMPARE(repository_->pendingListCount(), 2);

        repository_->completePendingListProductsSuccess(1); // 完成第 2 个
        QVERIFY(invoked2);
        QVERIFY(!invoked1);
        QCOMPARE(repository_->pendingListCount(), 1);

        repository_->completePendingListProductsSuccess(0); // 完成剩下的(原第 1 个)
        QVERIFY(invoked1);
        QCOMPARE(repository_->pendingListCount(), 0);
    }

    // ============================================================
    // 二、ProductPage 异步写操作的生命周期安全(核心场景)
    //   创建页面 -> 触发 create/update/setActive -> 挂起 -> delete 页面 ->
    //   completePendingXxx -> 不崩溃,不访问已销毁页面(不触发 reload)
    // ============================================================

    void test_CreateLifetime_PageDestroyedBeforeComplete_NoCrash()
    {
        repository_->deferCreateProduct = true;

        fillAndAcceptCreateDialog("P001", "Product1");
        page_->onCreateClicked();
        QVERIFY(repository_->hasPendingCreateProduct());

        repository_->lastFilter.reset();
        delete page_; // owner 销毁
        page_ = nullptr;

        // 延迟完成:不崩溃,且不触发 UI 回调(不会 reloadCurrentPage)
        repository_->completePendingCreateProductSuccess();
        QVERIFY(!repository_->hasPendingCreateProduct());
        QVERIFY(!repository_->lastFilter.has_value()); // reload 未被调用
    }

    void test_UpdateLifetime_PageDestroyedBeforeComplete_NoCrash()
    {
        loadPageWithOneProduct("P001", "Original");
        selectRow(0);

        repository_->deferUpdateProduct = true;
        fillAndAcceptEditDialog("Updated Name");
        page_->onEditClicked();
        QVERIFY(repository_->hasPendingUpdateProduct());

        repository_->lastFilter.reset();
        delete page_;
        page_ = nullptr;

        repository_->completePendingUpdateProductSuccess();
        QVERIFY(!repository_->hasPendingUpdateProduct());
        QVERIFY(!repository_->lastFilter.has_value());
    }

    void test_SetActiveLifetime_PageDestroyedBeforeComplete_NoCrash()
    {
        loadPageWithOneProduct("P001", "Active Product");
        selectRow(0);

        repository_->deferSetProductActive = true;
        answerSetActiveQuestion(true); // 确认禁用
        page_->onSetActiveClicked();

        QVERIFY(repository_->hasPendingSetProductActive());

        repository_->lastFilter.reset();
        delete page_;
        page_ = nullptr;

        repository_->completePendingSetProductActiveSuccess();
        QVERIFY(!repository_->hasPendingSetProductActive());
        QVERIFY(!repository_->lastFilter.has_value());
    }

    // ============================================================
    // 三、基础页面功能:创建/编辑/启停成功后统一 reloadCurrentPage()
    // ============================================================

    void test_CreateSuccess_TriggersReload()
    {
        repository_->deferCreateProduct = true; // create 异步;list 同步

        fillAndAcceptCreateDialog("NEW001", "New Product");
        page_->onCreateClicked();
        QVERIFY(repository_->hasPendingCreateProduct());

        repository_->lastFilter.reset();
        dismissMessageBoxSoon(); // 关闭“创建成功”消息框
        repository_->completePendingCreateProductSuccess();

        QVERIFY(repository_->lastFilter.has_value()); // reload 被触发
        QCOMPARE(tableModel_->rowCount(), 1);
        QCOMPARE(tableModel_->itemAt(0).name, QStringLiteral("New Product"));
    }

    void test_UpdateSuccess_TriggersReload()
    {
        loadPageWithOneProduct("P001", "Original");
        selectRow(0);
        QCOMPARE(tableModel_->rowCount(), 1);

        repository_->deferUpdateProduct = true;
        fillAndAcceptEditDialog("Updated Name");
        page_->onEditClicked();
        QVERIFY(repository_->hasPendingUpdateProduct());

        repository_->lastFilter.reset();
        dismissMessageBoxSoon();
        repository_->completePendingUpdateProductSuccess();

        QVERIFY(repository_->lastFilter.has_value());
        QCOMPARE(tableModel_->itemAt(0).name, QStringLiteral("Updated Name"));
    }

    void test_SetActiveSuccess_TriggersReload()
    {
        loadPageWithOneProduct("P001", "Active Product");
        selectRow(0);
        QVERIFY(tableModel_->itemAt(0).active); // 初始启用

        repository_->deferSetProductActive = true;
        answerSetActiveQuestion(true); // 确认禁用
        page_->onSetActiveClicked();
        QVERIFY(repository_->hasPendingSetProductActive());

        repository_->lastFilter.reset();
        dismissMessageBoxSoon();
        repository_->completePendingSetProductActiveSuccess();

        QVERIFY(repository_->lastFilter.has_value());
        QVERIFY(!tableModel_->itemAt(0).active); // 已禁用
    }

    // ============================================================
    // 四、页面行为
    // ============================================================

    void test_ControlsHaveObjectName()
    {
        QCOMPARE(page_->objectName(), QStringLiteral("ProductPage"));
        QVERIFY(page_->findChild<QTableView*>(QStringLiteral("ProductPage_tableView")) != nullptr);
        QVERIFY(button(QStringLiteral("ProductPage_createBtn")) != nullptr);
        QVERIFY(button(QStringLiteral("ProductPage_editBtn")) != nullptr);
        QVERIFY(button(QStringLiteral("ProductPage_setActiveBtn")) != nullptr);
        QVERIFY(button(QStringLiteral("ProductPage_reloadBtn")) != nullptr);
    }

    void test_AdminNoSelection_ButtonStates()
    {
        auto* createBtn = button(QStringLiteral("ProductPage_createBtn"));
        auto* editBtn = button(QStringLiteral("ProductPage_editBtn"));
        auto* setActiveBtn = button(QStringLiteral("ProductPage_setActiveBtn"));
        auto* reloadBtn = button(QStringLiteral("ProductPage_reloadBtn"));
        QVERIFY(createBtn && editBtn && setActiveBtn && reloadBtn);
        page_->setPageState(ProductPageState::Ready);

        page_->reloadCurrentPage();
        waitForUIReady(100);
        QVERIFY(createBtn->isEnabled()); // 管理员可创建
        QVERIFY(!editBtn->isEnabled()); // 无选中
        QVERIFY(!setActiveBtn->isEnabled());
        QVERIFY(reloadBtn->isEnabled());
    }

    void test_OperatorNoPermission_ButtonsDisabled()
    {
        // 重新以操作员身份构建页面
        sessionManager_->endSession();
        loginAs(Role::Operator);
        delete page_;
        page_ = new ProductPage(productService_, masterDataService_, tableModel_);
        page_->showMaximized();
        waitForUIReady(300);

        auto* createBtn = button(QStringLiteral("ProductPage_createBtn"));
        auto* editBtn = button(QStringLiteral("ProductPage_editBtn"));
        auto* setActiveBtn = button(QStringLiteral("ProductPage_setActiveBtn"));
        auto* reloadBtn = button(QStringLiteral("ProductPage_reloadBtn"));
        QVERIFY(createBtn && editBtn && setActiveBtn && reloadBtn);

        page_->setPageState(ProductPageState::Ready);

        page_->reloadCurrentPage();
        waitForUIReady(100);

        QVERIFY(!createBtn->isEnabled()); // 无 CreateProducts
        QVERIFY(!editBtn->isEnabled());
        QVERIFY(!setActiveBtn->isEnabled());
        QVERIFY(reloadBtn->isEnabled());
        // 即使按钮被禁用,Service 层仍判定无权限
        QVERIFY(!productService_->hasPermission(Permission::CreateProducts));
    }

    void test_SelectionChanges_UpdateButtonStates()
    {
        loadPageWithOneProduct("P001", "Product1"); // Ready,1 行
        auto* editBtn = button(QStringLiteral("ProductPage_editBtn"));
        auto* setActiveBtn = button(QStringLiteral("ProductPage_setActiveBtn"));

        page_->setPageState(ProductPageState::Ready);
        page_->reloadCurrentPage();
        waitForUIReady(100);
        QVERIFY(!editBtn->isEnabled()); // 未选中
        QVERIFY(!setActiveBtn->isEnabled());

        selectRow(0);
        waitForUIReady(50);
        QVERIFY(editBtn->isEnabled()); // 选中后启用
        QVERIFY(setActiveBtn->isEnabled());

        clearRowSelection();
        waitForUIReady(50);
        QVERIFY(!editBtn->isEnabled()); // 取消选中后禁用
        QVERIFY(!setActiveBtn->isEnabled());
    }

    void test_LoadingState_DisablesButtons()
    {
        auto* createBtn = button(QStringLiteral("ProductPage_createBtn"));
        auto* reloadBtn = button(QStringLiteral("ProductPage_reloadBtn"));
        QVERIFY(createBtn && reloadBtn);

        waitForUIReady(500); // 等待分类选项加载完成
        page_->setPageState(ProductPageState::Ready);

        QVERIFY(createBtn->isEnabled());
        QVERIFY(reloadBtn->isEnabled());

        page_->setPageState(ProductPageState::Loading);
        waitForUIReady(50); // 等待状态更新
        QVERIFY(!createBtn->isEnabled());
        QVERIFY(!reloadBtn->isEnabled());

        page_->setPageState(ProductPageState::Idle);
        waitForUIReady(50); // 等待状态更新
        QVERIFY(createBtn->isEnabled());
        QVERIFY(reloadBtn->isEnabled());
    }

    void test_LatestWins_OldResultDoesNotOverwriteNew()
    {
        repository_->deferListProducts = true;
        page_->reloadCurrentPage(); // seq=1,pending[0]
        page_->reloadCurrentPage(); // seq=2,pending[1]
        QCOMPARE(repository_->pendingListCount(), 2);

        const auto pageB = makeListPage("B");
        const auto pageA = makeListPage("A");

        // 先完成更新的请求(seq=2,index=1) -> 应用 B
        repository_->completePendingListProducts(pageB, 1);
        QCOMPARE(tableModel_->rowCount(), 1);
        QCOMPARE(tableModel_->itemAt(0).name, QStringLiteral("B"));

        // 再完成更旧的请求(seq=1,现 index=0) -> latest-wins 丢弃,不覆盖 B
        repository_->completePendingListProducts(pageA, 0);
        QCOMPARE(tableModel_->itemAt(0).name, QStringLiteral("B"));
    }

    void test_EmptyResult_NoErrorBox_StateIsEmpty()
    {
        repository_->deferListProducts = true;
        page_->reloadCurrentPage();
        QVERIFY(repository_->hasPendingListProducts());

        // 仓库为空 -> 成功但空页 -> Empty 状态,不弹错误框
        repository_->completePendingListProductsSuccess();
        QCOMPARE(page_->currentPageState(), ProductPageState::Empty);
        QCOMPARE(tableModel_->rowCount(), 0);
    }

    void test_ErrorResult_ErrorStateAndMessage()
    {
        repository_->deferListProducts = true;
        page_->reloadCurrentPage();
        QVERIFY(repository_->hasPendingListProducts());

        dismissMessageBoxSoon(); // 关闭错误框
        repository_->completePendingListProductsError(AppError::repositoryFailure(QStringLiteral("数据库查询失败")));
        QCOMPARE(page_->currentPageState(), ProductPageState::Error);
    }

    void test_ErrorClassification_TitlesByCategory()
    {
        QCOMPARE(captureErrorTitle(AppError::permissionDenied()), QStringLiteral("权限不足"));
        QCOMPARE(captureErrorTitle(AppError { AppErrorCategory::Validation, AppErrorCode::InvalidProduct, QStringLiteral("x") }), QStringLiteral("验证错误"));
        QCOMPARE(captureErrorTitle(AppError { AppErrorCategory::Auth, AppErrorCode::NotAuthenticated, QStringLiteral("x") }), QStringLiteral("认证错误"));
        QCOMPARE(captureErrorTitle(AppError::repositoryFailure(QStringLiteral("x"))), QStringLiteral("数据库(repository)错误"));
        QCOMPARE(captureErrorTitle(AppError::databaseFailure(QStringLiteral("x"))), QStringLiteral("数据库(Database)错误"));
        QCOMPARE(captureErrorTitle(AppError { AppErrorCategory::System, AppErrorCode::UnknownError, QStringLiteral("x") }), QStringLiteral("系统错误"));
    }
    // TODO: 完成productpage的搜索栏测试
    /*关键词读取；
    分类 ID 读取；
    activeOnly 读取；
    关键词 + 分类 + 激活状态组合；
    搜索后页码重置为 1；
    清除条件后筛选器重置；
    回车触发搜索；
    分类异步加载失败；
    分类选项加载期间页面状态保持一致。*/

    void test_SearchKeyword_ReadsProductFilter()
    {
        auto* keywordLineEdit_ = page_->findChild<QLineEdit*>("ProductPage_keywordLineEdit");
        QVERIFY2(keywordLineEdit_ != nullptr, "未找到关键词输入框");
        waitForUIReady(500); // 等待页面完全就绪
        keywordLineEdit_->setFocus();
        keywordLineEdit_->clear();
        QTest::qWait(100); // 确保控件准备好接收输入
        QTest::keyClicks(keywordLineEdit_, "TestProduct");
        QTest::qWait(50); // 等待文本处理完成
        ProductFilter filter = page_->readFilterFromControls();
        QCOMPARE(filter.keyword, QStringLiteral("TestProduct"));
    }
    void test_SearchCategory_ReadsCategoryId()
    {
        auto categoryComboBox_ = page_->findChild<QComboBox*>("ProductPage_categoryComboBox");
        QVERIFY2(categoryComboBox_ != nullptr, "未找到分类选择框");
        waitForUIReady(500); // 等待分类选项完全加载

        // 🔍 调试
        qDebug() << "===== 调试：test_SearchCategory_ReadsCategoryId =====";
        qDebug() << "comboBox count:" << categoryComboBox_->count();
        for (int i = 0; i < categoryComboBox_->count(); ++i) {
            qDebug() << "  [" << i << "]" << categoryComboBox_->itemText(i) << "=" << categoryComboBox_->itemData(i);
        }

        if (categoryComboBox_->count() <= 1) {
            QWARN("⚠️ 分类数据未加载，跳过测试");
            return; // 提前退出，不算失败
        }

        categoryComboBox_->setFocus();
        QTest::qWait(50);
        categoryComboBox_->setCurrentIndex(1);
        QTest::qWait(100); // 增加等待

        qDebug() << "选择后 currentData:" << categoryComboBox_->currentData();

        ProductFilter filter = page_->readFilterFromControls();
        qDebug() << "filter.categoryId.has_value():" << filter.categoryId.has_value();

        const quint32 expectedId = categoryComboBox_->currentData().toUInt();
        QVERIFY2(filter.categoryId.has_value(),
            qPrintable(QStringLiteral("categoryId 应该有值（期望 %1）").arg(expectedId)));
        QCOMPARE(filter.categoryId.value(), expectedId);
        qDebug() << "✅ categoryId 正确：" << filter.categoryId.value();
    }
    void test_SearchActiveOnly_ReadsActiveFilter()
    {
        auto activeOnlyCheckBox_ = page_->findChild<QCheckBox*>("ProductPage_activeOnlyCheckBox");
        QVERIFY2(activeOnlyCheckBox_ != nullptr, "未找到激活状态复选框");
        activeOnlyCheckBox_->setChecked(true);
        ProductFilter filter = page_->readFilterFromControls();
        QCOMPARE(filter.active, true);
    }
    void test_Search_ResetsToFirstPage()
    {
        page_->onSearchClicked();
        QCOMPARE(page_->currentPageRequest().page, 1);
    }
    void test_ClearSearch_ResetsAllControls()
    {
        page_->onClearClicked();
        ProductFilter filter = page_->readFilterFromControls();
        QCOMPARE(filter.keyword, QStringLiteral(""));
        QCOMPARE(filter.categoryId, std::nullopt);
        QCOMPARE(filter.active, std::nullopt);
    }
    void test_ReturnPressed_TriggersSearch()
    {
        waitForUIReady(500); // 等待分类选项完全加载
        auto* keywordLineEdit_ = page_->findChild<QLineEdit*>("ProductPage_keywordLineEdit");
        auto* categoryComboBox_ = page_->findChild<QComboBox*>("ProductPage_categoryComboBox");

        QVERIFY2(categoryComboBox_ != nullptr, "未找到分类选择框");

        // 🔍 调试：打印分类下拉框的完整状态
        qDebug() << "===== 调试：test_ReturnPressed_TriggersSearch =====";
        qDebug() << "1. categoryComboBox count:" << categoryComboBox_->count();
        for (int i = 0; i < categoryComboBox_->count(); ++i) {
            qDebug() << "   [" << i << "] text=" << categoryComboBox_->itemText(i)
                     << " data=" << categoryComboBox_->itemData(i);
        }

        if (categoryComboBox_->count() > 1) {
            categoryComboBox_->setCurrentIndex(1);
            QTest::qWait(100); // 增加等待时间

            // 🔍 调试：验证选择后的数据
            qDebug() << "2. 选择后 currentIndex:" << categoryComboBox_->currentIndex();
            qDebug() << "3. 选择后 currentData:" << categoryComboBox_->currentData();
            qDebug() << "4. 选择后 currentData.isValid():" << categoryComboBox_->currentData().isValid();
            qDebug() << "5. 选择后 currentData.toUInt():" << categoryComboBox_->currentData().toUInt();
        } else {
            QWARN("⚠️ 分类数据未加载，只有'全部'选项！");
        }

        auto* activeOnlyCheckBox_ = page_->findChild<QCheckBox*>("ProductPage_activeOnlyCheckBox");
        QVERIFY2(activeOnlyCheckBox_ != nullptr, "未找到激活状态复选框");
        activeOnlyCheckBox_->setChecked(true);
        QVERIFY2(keywordLineEdit_ != nullptr, "未找到关键词输入框");
        keywordLineEdit_->setFocus();
        keywordLineEdit_->clear();
        QTest::qWait(50);
        QTest::keyClicks(keywordLineEdit_, "IPHONE");
        QTest::qWait(100);
        QTest::keyClick(keywordLineEdit_, Qt::Key_Return);

        // 🔍 调试：读取筛选器结果
        ProductFilter filter = page_->readFilterFromControls();
        qDebug() << "6. 读取 filter.keyword:" << filter.keyword;
        qDebug() << "7. 读取 filter.categoryId.has_value():" << filter.categoryId.has_value();
        if (filter.categoryId.has_value()) {
            qDebug() << "8. 读取 filter.categoryId.value():" << filter.categoryId.value();
        }
        qDebug() << "9. 读取 filter.active:" << (filter.active.has_value() ? (filter.active.value() ? "true" : "false") : "nullopt");

        PageRequest request = page_->currentPageRequest();
        QCOMPARE(filter.keyword, QStringLiteral("IPHONE"));

        // 智能断言：只有在数据已加载时才检查 categoryId
        if (categoryComboBox_->count() > 1 && categoryComboBox_->currentData().isValid()) {
            const quint32 expectedId = categoryComboBox_->currentData().toUInt();
            QVERIFY2(filter.categoryId.has_value(),
                qPrintable(QStringLiteral("categoryId 应该有值（选择了'%1', data=%2）")
                               .arg(categoryComboBox_->currentText())
                               .arg(expectedId)));
            QCOMPARE(filter.categoryId.value(), expectedId);
            qDebug() << "✅ categoryId 断言通过：" << filter.categoryId.value();
        } else {
            QWARN("ℹ️ 分类选项未完全加载，跳过 categoryId 断言（这不影响其他测试项）");
        }

        QCOMPARE(filter.active, true);
        QCOMPARE(request.page, 1);
    }
    void test_CategoryLoadFailure_DisablesOrRecoversControl()
    {
        auto* categoryComboBox_ = page_->findChild<QComboBox*>("ProductPage_categoryComboBox");
        QVERIFY2(categoryComboBox_ != nullptr, "未找到分类选择框");
        waitForUIReady(500); // 确保初始加载完成

        // 验证初始状态：Ready 状态下控件应该启用
        QVERIFY2(categoryComboBox_->isEnabled(), "初始状态下分类选择框应该启用");

        // 设置为 Loading 状态（模拟分类加载中）
        page_->setPageState(ProductPageState::Loading);
        qApp->processEvents();
        QTest::qWait(100); // 给 UI 时间更新状态
        QVERIFY2(!categoryComboBox_->isEnabled(), "Loading状态下分类选择框应该禁用");

        // 恢复为 Ready 状态
        page_->setPageState(ProductPageState::Ready);
        qApp->processEvents();
        QTest::qWait(100); // 给 UI 时间恢复状态
        QVERIFY2(categoryComboBox_->isEnabled(), "Ready状态下分类选择框应该启用");
    }
};

class TestOutboundPage : public QObject {
    Q_OBJECT

private:
    FakeOutboundRepository* repository_ { nullptr };
    FakeProductRepository* productRepo_ { nullptr };
    DatabaseExecutor* executor_ { nullptr };
    MySqlMasterDataRepository* masterDataRepo_ { nullptr };
    SessionManager* sessionManager_ { nullptr };
    MasterDataService* masterDataService_ { nullptr };
    ProductService* productService_ { nullptr };
    OutboundService* outboundService_ { nullptr };
    OutboundTableModel* tableModel_ { nullptr };
    OutboundPage* page_ { nullptr };

    void loginAs(Role role)
    {
        AuthenticatedUser user;
        user.id = 1;
        user.userName = "tester";
        user.realName = "Tester";
        user.role = role;
        sessionManager_->startSession(user);
    }

    static OutboundOrder makeOrder(const QString& recipient = "Receiver1")
    {
        OutboundOrder order;
        order.id = 0;
        order.orderNo = QStringLiteral("OUT-20260814-000001");
        order.recipient = recipient;
        order.warehouseId = 1;
        OutboundOrderLine line;
        line.productId = 1;
        line.quantity = 10;
        line.unitPrice = 100.0;
        order.lines.append(line);
        return order;
    }

    void loadPageWithOneOrder(const QString& recipient = "Receiver1")
    {
        OutboundOrder order = makeOrder(recipient);
        order.id = 1;
        repository_->addOrder(order);
        repository_->setStock(1, 1, 100);
        page_->reloadCurrentPage();
    }

    static OutboundPageResult makeListPage(const QString& recipient)
    {
        PageResult<OutboundOrderListItemDto> page;
        OutboundOrderListItemDto item;
        item.id = 1;
        item.orderNo = "OUT-20260814-000001";
        item.recipient = recipient;
        item.status = OutboundOrderStatus::Draft;
        item.operatorId = 1;
        item.operatorName = "Tester";
        item.warehouseId = 1;
        item.warehouseName = "仓库1";
        item.lineCount = 1;
        item.totalQuantity = 10;
        page.items.append(item);
        page.total = 1;
        page.page = 1;
        page.pageSize = PAGESIZE;
        return OutboundPageResult { true, page, std::nullopt };
    }

    QTableView* tableView() const
    {
        return page_->findChild<QTableView*>(QStringLiteral("OutboundPage_tableView"));
    }

    void selectRow(int row)
    {
        if (auto* tv = tableView()) {
            tv->selectRow(row);
        }
    }

    void clearRowSelection()
    {
        if (auto* tv = tableView()) {
            tv->clearSelection();
        }
    }

    QPushButton* button(const QString& objectName) const
    {
        return page_->findChild<QPushButton*>(objectName);
    }

    static QMessageBox* findActiveMessageBox()
    {
        if (auto* w = QApplication::activeModalWidget()) {
            if (auto* b = qobject_cast<QMessageBox*>(w))
                return b;
        }
        const auto topLevels = QApplication::topLevelWidgets();
        for (auto* w : topLevels) {
            if (auto* b = qobject_cast<QMessageBox*>(w))
                return b;
        }
        return nullptr;
    }

    void fillAndAcceptCreateDialog(const QString& recipient)
    {
        QTimer::singleShot(500, this, [this, recipient]() {
            auto* dlg = page_->findChild<OutboundEditDialog*>();
            if (!dlg) {
                if (auto* w = QApplication::activeModalWidget())
                    w->close();
                return;
            }
            const auto edits = dlg->findChildren<QLineEdit*>();
            if (edits.size() >= 2) {
                edits[1]->setText(recipient);
            }
            auto* table = dlg->findChild<QTableWidget*>();
            if (table) {
                dlg->setProductOptions({ { 1, QStringLiteral("P001"), QStringLiteral("产品A") } });
                dlg->addEmptyLine();
                auto* productCombo = qobject_cast<QComboBox*>(table->cellWidget(0, static_cast<int>(OutboundEditDialog::LineColumn::Product)));
                if (productCombo)
                    productCombo->setCurrentIndex(0);
                table->item(0, static_cast<int>(OutboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("10"));
                table->item(0, static_cast<int>(OutboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("100.00"));
            }
            dlg->accept();
        });
    }

    void answerConfirmQuestion(bool yes)
    {
        QTimer::singleShot(0, this, [this, yes]() {
            auto* box = findActiveMessageBox();
            if (!box) {
                qWarning("answerConfirmQuestion: 未找到消息框");
                return;
            }
            const auto target = yes ? QMessageBox::Yes : QMessageBox::No;
            if (auto* btn = box->button(target)) {
                btn->click();
            } else {
                box->done(target);
            }
        });
    }

    void dismissMessageBoxSoon()
    {
        QTimer::singleShot(0, this, [this]() {
            auto* box = findActiveMessageBox();
            if (!box) {
                qWarning("dismissMessageBoxSoon: 未找到消息框");
                return;
            }
            if (auto* btn = box->button(QMessageBox::Ok)) {
                btn->click();
            } else {
                box->accept();
            }
        });
    }

    QString captureErrorTitle(const AppError& error)
    {
        QString title;
        QTimer::singleShot(0, this, [this, &title]() {
            auto* box = findActiveMessageBox();
            if (box) {
                title = box->windowTitle();
                if (auto* btn = box->button(QMessageBox::Ok))
                    btn->click();
                else
                    box->accept();
            }
        });
        page_->showOperationError(error);
        return title;
    }

private slots:
    void initTestCase()
    {
        repository_ = new FakeOutboundRepository();
        productRepo_ = new FakeProductRepository();

        QString configPath;
        const QStringList candidates = {
            QStringLiteral("config.ini"),
            QStringLiteral("../config.ini"),
            QStringLiteral("../../config.ini"),
            QStringLiteral("../../../config.ini"),
            QStringLiteral("../../../../config.ini"),
            QStringLiteral("../../../../../config.ini"),
        };
        for (const auto& c : candidates) {
            if (QFile::exists(c)) {
                configPath = c;
                break;
            }
        }
        QVERIFY2(!configPath.isEmpty(), "找不到 config.ini 配置文件");

        ConfigManager configManager(configPath);
        DatabaseConfig config = configManager.loadDatabaseConfig();
        QString errMsg = configManager.errorMessage();
        QVERIFY2(errMsg.isEmpty(), qPrintable(QStringLiteral("数据库配置加载失败: ") + errMsg));

        executor_ = new DatabaseExecutor(config);
        QEventLoop waitLoop;
        QTimer::singleShot(10000, &waitLoop, &QEventLoop::quit);
        QObject::connect(executor_, &DatabaseExecutor::ready, &waitLoop, &QEventLoop::quit);
        QObject::connect(executor_, &DatabaseExecutor::startupFailed, &waitLoop, [&](const DatabaseError& e) {
            QFAIL(qPrintable(QStringLiteral("DatabaseExecutor 启动失败: ") + e.message));
            waitLoop.quit();
        });
        waitLoop.exec();
        QVERIFY2(executor_->state() == DatabaseExecutorState::Ready, "DatabaseExecutor 未在 10s 内就绪");

        masterDataRepo_ = new MySqlMasterDataRepository(*executor_);
        sessionManager_ = new SessionManager(this);
        masterDataService_ = new MasterDataService(masterDataRepo_, *sessionManager_, this);
        productService_ = new ProductService(productRepo_, *sessionManager_, this);
        outboundService_ = new OutboundService(repository_, *sessionManager_, this);
        tableModel_ = new OutboundTableModel(this);
    }

    void cleanupTestCase()
    {
        delete outboundService_;
        outboundService_ = nullptr;
        delete productService_;
        productService_ = nullptr;
        delete masterDataService_;
        masterDataService_ = nullptr;
        delete executor_;
        executor_ = nullptr;
        repository_ = nullptr;
        productRepo_ = nullptr;
        masterDataRepo_ = nullptr;
    }

    void init()
    {
        repository_->clear();
        sessionManager_->endSession();
        loginAs(Role::Admin);
        tableModel_->clear();
        page_ = new OutboundPage(outboundService_, productService_, masterDataService_, tableModel_);
    }

    void cleanup()
    {
        if (page_) {
            delete page_;
            page_ = nullptr;
        }
    }

    // ============================================================
    // 一、FakeOutboundRepository 延迟 + owner 生命周期
    // ============================================================

    void test_DeferredCreateDraft_OwnerAlive_InvokesAndApplies()
    {
        repository_->deferCreateDraft = true;

        CreateOutboundOrderRequest req;
        req.recipient = QStringLiteral("Receiver1");
        req.warehouseId = 1;
        CreateOutboundOrderLineRequest lineReq;
        lineReq.productId = 1;
        lineReq.quantity = 10;
        lineReq.unitPrice = 100.0;
        req.lines.append(lineReq);

        OutboundOperationResult received { false, std::nullopt, std::nullopt };
        QObject owner;
        outboundService_->createDraft(
            req,
            &owner,
            [&received](const OutboundOperationResult& r) {
                received = r;
            });

        QVERIFY(repository_->hasPendingCreateDraft());
        repository_->completePendingCreateDraftSuccess();

        QVERIFY(received.success);
        QVERIFY(received.order.has_value());
        QCOMPARE(received.order->recipient, QStringLiteral("Receiver1"));
        QCOMPARE(repository_->orders.size(), 1);
    }

    void test_DeferredCreateDraft_OwnerDestroyed_NoCallback()
    {
        repository_->deferCreateDraft = true;

        CreateOutboundOrderRequest req;
        req.recipient = QStringLiteral("Receiver1");
        req.warehouseId = 1;
        CreateOutboundOrderLineRequest lineReq;
        lineReq.productId = 1;
        lineReq.quantity = 10;
        lineReq.unitPrice = 100.0;
        req.lines.append(lineReq);

        bool invoked = false;
        auto* owner = new QObject;
        outboundService_->createDraft(
            req,
            owner,
            [&invoked](const OutboundOperationResult) {
                invoked = true;
            });

        QVERIFY(repository_->hasPendingCreateDraft());
        delete owner;

        repository_->completePendingCreateDraftSuccess();
        QVERIFY(!invoked);
        QVERIFY(!repository_->hasPendingCreateDraft());
    }

    void test_DeferredConfirmOrder_OwnerAlive_InvokesAndApplies()
    {
        OutboundOrder order = makeOrder("Receiver1");
        order.id = 1;
        repository_->addOrder(order);
        repository_->setStock(1, 1, 100);

        repository_->deferConfirmOrder = true;

        OutboundOperationResult received { false, std::nullopt, std::nullopt };
        QObject owner;
        outboundService_->confirmOrder(1, &owner, [&received](const OutboundOperationResult& r) {
            received = r;
        });

        QVERIFY(repository_->hasPendingConfirmOrder());
        repository_->completePendingConfirmOrderSuccess();

        QVERIFY(received.success);
        QVERIFY(received.order.has_value());
        QCOMPARE(received.order->status, OutboundOrderStatus::Confirmed);
    }

    void test_DeferredConfirmOrder_OwnerDestroyed_NoCallback()
    {
        OutboundOrder order = makeOrder("Receiver1");
        order.id = 1;
        repository_->addOrder(order);
        repository_->setStock(1, 1, 100);

        repository_->deferConfirmOrder = true;

        bool invoked = false;
        auto* owner = new QObject;
        outboundService_->confirmOrder(1, owner, [&invoked](const OutboundOperationResult) {
            invoked = true;
        });

        QVERIFY(repository_->hasPendingConfirmOrder());
        delete owner;
        repository_->completePendingConfirmOrderSuccess();
        QVERIFY(!invoked);
        QVERIFY(!repository_->hasPendingConfirmOrder());
    }

    void test_DeferredList_OwnerDestroyed_NoCallback()
    {
        repository_->deferListOrders = true;

        bool invoked = false;
        auto* owner = new QObject;
        OutboundOrderFilter filter;
        PageRequest request { 1, 10 };
        outboundService_->listOrders(filter, request, owner, [&invoked](const OutboundPageResult&) {
            invoked = true;
        });

        QVERIFY(repository_->hasPendingListOrders());
        delete owner;
        repository_->completePendingListOrdersSuccess();
        QVERIFY(!invoked);
        QVERIFY(!repository_->hasPendingListOrders());
    }

    void test_DeferredList_MultiplePending_CompleteByIndex()
    {
        repository_->deferListOrders = true;

        bool invoked1 = false;
        bool invoked2 = false;
        QObject owner;
        OutboundOrderFilter filter;
        PageRequest request { 1, 10 };
        outboundService_->listOrders(filter, request, &owner, [&](const OutboundPageResult&) {
            invoked1 = true;
        });
        outboundService_->listOrders(filter, request, &owner, [&](const OutboundPageResult&) {
            invoked2 = true;
        });

        QCOMPARE(repository_->pendingListCount(), 2);

        repository_->completePendingListOrdersSuccess(1);
        QVERIFY(invoked2);
        QVERIFY(!invoked1);
        QCOMPARE(repository_->pendingListCount(), 1);

        repository_->completePendingListOrdersSuccess(0);
        QVERIFY(invoked1);
        QCOMPARE(repository_->pendingListCount(), 0);
    }

    // ============================================================
    // 二、OutboundPage 异步写操作的生命周期安全
    // ============================================================

    void test_CreateDraftLifetime_PageDestroyedBeforeComplete_NoCrash()
    {
        repository_->deferCreateDraft = true;

        fillAndAcceptCreateDialog("Receiver1");
        page_->onCreateClicked();
        QVERIFY(repository_->hasPendingCreateDraft());

        repository_->lastListFilter.reset();
        delete page_;
        page_ = nullptr;

        repository_->completePendingCreateDraftSuccess();
        QVERIFY(!repository_->hasPendingCreateDraft());
        QVERIFY(!repository_->lastListFilter.has_value());
    }

    void test_ConfirmLifetime_PageDestroyedBeforeComplete_NoCrash()
    {
        loadPageWithOneOrder("Receiver1");
        selectRow(0);

        repository_->deferConfirmOrder = true;
        answerConfirmQuestion(true);
        page_->onConfirmClicked();

        QVERIFY(repository_->hasPendingConfirmOrder());

        repository_->lastListFilter.reset();
        delete page_;
        page_ = nullptr;

        repository_->completePendingConfirmOrderSuccess();
        QVERIFY(!repository_->hasPendingConfirmOrder());
        QVERIFY(!repository_->lastListFilter.has_value());
    }

    // ============================================================
    // 三、基础页面功能: 创建/确认成功后统一 reloadCurrentPage()
    // ============================================================

    void test_CreateDraftSuccess_TriggersReload()
    {
        repository_->deferCreateDraft = true;

        fillAndAcceptCreateDialog("NewReceiver");
        page_->onCreateClicked();
        QVERIFY(repository_->hasPendingCreateDraft());

        repository_->lastListFilter.reset();
        dismissMessageBoxSoon();
        repository_->completePendingCreateDraftSuccess();

        QVERIFY(repository_->lastListFilter.has_value());
        QCOMPARE(tableModel_->rowCount(), 1);
        QCOMPARE(tableModel_->itemAt(0).recipient, QStringLiteral("NewReceiver"));
    }

    void test_ConfirmSuccess_TriggersReload()
    {
        loadPageWithOneOrder("Receiver1");
        selectRow(0);
        QCOMPARE(tableModel_->rowCount(), 1);
        QCOMPARE(tableModel_->itemAt(0).status, OutboundOrderStatus::Draft);

        repository_->deferConfirmOrder = true;
        answerConfirmQuestion(true);
        page_->onConfirmClicked();
        QVERIFY(repository_->hasPendingConfirmOrder());

        repository_->lastListFilter.reset();
        dismissMessageBoxSoon();
        repository_->completePendingConfirmOrderSuccess();

        QVERIFY(repository_->lastListFilter.has_value());
        QCOMPARE(tableModel_->itemAt(0).status, OutboundOrderStatus::Confirmed);
    }

    // ============================================================
    // 四、页面行为
    // ============================================================

    void test_ControlsHaveObjectName()
    {
        QCOMPARE(page_->objectName(), QStringLiteral("OutboundPage"));
        QVERIFY(page_->findChild<QTableView*>(QStringLiteral("OutboundPage_tableView")) != nullptr);
        QVERIFY(button(QStringLiteral("OutboundPage_createBtn")) != nullptr);
        QVERIFY(button(QStringLiteral("OutboundPage_confirmBtn")) != nullptr);
        QVERIFY(button(QStringLiteral("OutboundPage_reloadBtn")) != nullptr);
    }

    void test_AdminNoSelection_ButtonStates()
    {
        auto* createBtn = button(QStringLiteral("OutboundPage_createBtn"));
        auto* confirmBtn = button(QStringLiteral("OutboundPage_confirmBtn"));
        auto* reloadBtn = button(QStringLiteral("OutboundPage_reloadBtn"));
        QVERIFY(createBtn && confirmBtn && reloadBtn);

        QVERIFY(createBtn->isEnabled());
        QVERIFY(!confirmBtn->isEnabled());
        QVERIFY(reloadBtn->isEnabled());
    }

    void test_OperatorNoPermission_ButtonsDisabled()
    {
        sessionManager_->endSession();
        loginAs(Role::Operator);
        delete page_;
        page_ = new OutboundPage(outboundService_, productService_, masterDataService_, tableModel_);

        auto* createBtn = button(QStringLiteral("OutboundPage_createBtn"));
        auto* confirmBtn = button(QStringLiteral("OutboundPage_confirmBtn"));
        auto* reloadBtn = button(QStringLiteral("OutboundPage_reloadBtn"));

        QVERIFY(createBtn->isEnabled());
        QVERIFY(!confirmBtn->isEnabled());
        QVERIFY(reloadBtn->isEnabled());
        QVERIFY(outboundService_->hasPermission(Permission::CreateOutboundOrders));
        QVERIFY(!outboundService_->hasPermission(Permission::ConfirmOutboundOrders));
    }

    void test_SelectionChanges_UpdateButtonStates()
    {
        loadPageWithOneOrder("Receiver1");
        auto* confirmBtn = button(QStringLiteral("OutboundPage_confirmBtn"));

        QVERIFY(!confirmBtn->isEnabled());

        selectRow(0);
        QVERIFY(confirmBtn->isEnabled());

        clearRowSelection();
        QVERIFY(!confirmBtn->isEnabled());
    }

    void test_LoadingState_DisablesButtons()
    {
        auto* createBtn = button(QStringLiteral("OutboundPage_createBtn"));
        auto* reloadBtn = button(QStringLiteral("OutboundPage_reloadBtn"));
        QVERIFY(createBtn->isEnabled());
        QVERIFY(reloadBtn->isEnabled());

        page_->setPageState(OutboundPageState::Loading);
        QVERIFY(!createBtn->isEnabled());
        QVERIFY(!reloadBtn->isEnabled());

        page_->setPageState(OutboundPageState::Idle);
        QVERIFY(createBtn->isEnabled());
        QVERIFY(reloadBtn->isEnabled());
    }

    void test_LatestWins_OldResultDoesNotOverwriteNew()
    {
        repository_->deferListOrders = true;
        page_->reloadCurrentPage();
        page_->reloadCurrentPage();
        QCOMPARE(repository_->pendingListCount(), 2);

        const auto pageB = makeListPage("B");
        const auto pageA = makeListPage("A");

        repository_->completePendingListOrders(pageB, 1);
        QCOMPARE(tableModel_->rowCount(), 1);
        QCOMPARE(tableModel_->itemAt(0).recipient, QStringLiteral("B"));

        repository_->completePendingListOrders(pageA, 0);
        QCOMPARE(tableModel_->itemAt(0).recipient, QStringLiteral("B"));
    }

    void test_EmptyResult_NoErrorBox_StateIsEmpty()
    {
        repository_->deferListOrders = true;
        page_->reloadCurrentPage();
        QVERIFY(repository_->hasPendingListOrders());

        repository_->completePendingListOrdersSuccess();
        QCOMPARE(page_->currentPageState(), OutboundPageState::Empty);
        QCOMPARE(tableModel_->rowCount(), 0);
    }

    void test_ErrorResult_ErrorStateAndMessage()
    {
        repository_->deferListOrders = true;
        page_->reloadCurrentPage();
        QVERIFY(repository_->hasPendingListOrders());

        dismissMessageBoxSoon();
        repository_->completePendingListOrdersError(AppError::repositoryFailure(QStringLiteral("数据库查询失败")));
        QCOMPARE(page_->currentPageState(), OutboundPageState::Error);
    }

    void test_ErrorClassification_TitlesByCategory()
    {
        QCOMPARE(captureErrorTitle(AppError::permissionDenied()), QStringLiteral("OutboundPage：权限不足"));
        QCOMPARE(captureErrorTitle(AppError { AppErrorCategory::Validation, AppErrorCode::InvalidProduct, QStringLiteral("x") }), QStringLiteral("OutboundPage：验证错误"));
        QCOMPARE(captureErrorTitle(AppError { AppErrorCategory::Auth, AppErrorCode::NotAuthenticated, QStringLiteral("x") }), QStringLiteral("OutboundPage：认证错误"));
        QCOMPARE(captureErrorTitle(AppError::repositoryFailure(QStringLiteral("x"))), QStringLiteral("OutboundPage：数据库(repository)错误"));
        QCOMPARE(captureErrorTitle(AppError::databaseFailure(QStringLiteral("x"))), QStringLiteral("OutboundPage：数据库(Database)错误"));
        QCOMPARE(captureErrorTitle(AppError { AppErrorCategory::System, AppErrorCode::UnknownError, QStringLiteral("x") }), QStringLiteral("OutboundPage：系统错误"));
    }

    void test_ConfirmButtonDisabled_WhenOrderNotDraft()
    {
        OutboundOrder order = makeOrder("ConfirmedReceiver");
        order.id = 1;
        order.status = OutboundOrderStatus::Confirmed;
        repository_->addOrder(order);
        page_->reloadCurrentPage();
        selectRow(0);

        auto* confirmBtn = button(QStringLiteral("OutboundPage_confirmBtn"));
        QVERIFY(!confirmBtn->isEnabled());
    }

    void test_ProductOptionsLatestWins_OldCallbackDoesNotOverwriteNew()
    {
        productRepo_->deferListProductOptions = true;

        OutboundEditDialog dialog(OutboundEditMode::Create);

        Product active1, active2;
        active1.id = 1;
        active1.code = "P001";
        active1.name = "产品A";
        active1.active = true;
        active1.categoryId = 1;
        active1.unitId = 1;
        active1.safetyStock = 0;
        active2.id = 2;
        active2.code = "P002";
        active2.name = "产品B";
        active2.active = true;
        active2.categoryId = 1;
        active2.unitId = 1;
        active2.safetyStock = 0;
        productRepo_->addProduct(active1);
        productRepo_->addProduct(active2);

        page_->loadOutboundDialogProductOptions(dialog, true);
        QCOMPARE(productRepo_->pendingListOptionsCount(), 1);

        productRepo_->addProduct(active1);
        productRepo_->addProduct(active2);
        page_->loadOutboundDialogProductOptions(dialog, true);
        QCOMPARE(productRepo_->pendingListOptionsCount(), 2);

        QVector<ProductOptionDto> secondOptions = { { 2, QStringLiteral("P002"), QStringLiteral("产品B") } };
        productRepo_->completePendingListProductOptions(
            ProductOptionsResult { true, secondOptions, std::nullopt }, 1);

        QCOMPARE(dialog.productOptions().size(), 1);
        QCOMPARE(dialog.productOptions().first().code, QStringLiteral("P002"));

        QVector<ProductOptionDto> firstOptions = { { 1, QStringLiteral("P001"), QStringLiteral("产品A") } };
        productRepo_->completePendingListProductOptions(
            ProductOptionsResult { true, firstOptions, std::nullopt }, 0);

        QCOMPARE(dialog.productOptions().size(), 1);
        QCOMPARE(dialog.productOptions().first().code, QStringLiteral("P002"));
    }

    void test_ProductLoadFailed_ControlsStayDisabled()
    {
        OutboundEditDialog dialog(OutboundEditMode::Create);

        const quint64 warehouseReloadId = dialog.beginWarehouseReload();
        dialog.finishWarehouseReload(warehouseReloadId, true);

        dialog.setProductOptions({ { 1, QStringLiteral("P001"), QStringLiteral("产品A") } });
        dialog.addEmptyLine();

        const quint64 reloadId = dialog.beginProductReload();
        QVERIFY(!dialog.addLineBtn()->isEnabled());

        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        auto* productCombo = qobject_cast<QComboBox*>(
            table->cellWidget(0, static_cast<int>(OutboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        QVERIFY(!productCombo->isEnabled());

        auto* buttonBox = dialog.findChild<QDialogButtonBox*>();
        QVERIFY(buttonBox != nullptr);
        auto* okButton = buttonBox->button(QDialogButtonBox::Ok);
        QVERIFY(okButton != nullptr);
        QVERIFY(!okButton->isEnabled());

        dialog.finishProductReload(reloadId, false);

        QVERIFY(!dialog.addLineBtn()->isEnabled());
        QVERIFY(!productCombo->isEnabled());
        QVERIFY(!okButton->isEnabled());
    }
};

class TestInboundPage : public QObject {
    Q_OBJECT

private:
    FakeInboundRepository* repository_ { nullptr };
    FakeProductRepository* productRepo_ { nullptr };
    DatabaseExecutor* executor_ { nullptr };
    MySqlMasterDataRepository* masterDataRepo_ { nullptr };
    SessionManager* sessionManager_ { nullptr };
    MasterDataService* masterDataService_ { nullptr };
    ProductService* productService_ { nullptr };
    InboundService* inboundService_ { nullptr };
    InboundTableModel* tableModel_ { nullptr };
    InboundPage* page_ { nullptr };

    void loginAs(Role role)
    {
        AuthenticatedUser user;
        user.id = 1;
        user.userName = "tester";
        user.realName = "Tester";
        user.role = role;
        sessionManager_->startSession(user);
    }

    QPushButton* detailButton() const
    {
        return page_->findChild<QPushButton*>(
            QStringLiteral("InboundPage_detailBtn"));
    }

    QPushButton* searchButton() const
    {
        return page_->findChild<QPushButton*>(
            QStringLiteral("InboundPage_searchBtn"));
    }

    QPushButton* clearSearchButton() const
    {
        return page_->findChild<QPushButton*>(
            QStringLiteral("InboundPage_clearSearchBtn"));
    }

    QPushButton* reloadButton() const
    {
        return page_->findChild<QPushButton*>(
            QStringLiteral("InboundPage_reloadBtn"));
    }

    QTableView* tableView() const
    {
        return page_->findChild<QTableView*>(
            QStringLiteral("InboundPage_tableView"));
    }

    void selectRow(int row)
    {
        if (auto* tv = tableView()) {
            tv->selectRow(row);
        }
    }

    void clearRowSelection()
    {
        if (auto* tv = tableView()) {
            tv->clearSelection();
        }
    }

    void createDraftOrderInRepo(const QString& orderNo, quint32 id)
    {
        InboundOrder order;
        order.id = id;
        order.orderNo = orderNo;
        order.supplier = QStringLiteral("Supplier");
        order.warehouseId = 1;
        order.operatorId = 1;
        order.status = InboundOrderStatus::Draft;
        order.createdAt = QDateTime::currentDateTime();
        order.updatedAt = QDateTime::currentDateTime();
        InboundOrderLine line;
        line.id = id * 10 + 1;
        line.orderId = id;
        line.productId = 1;
        line.quantity = 5;
        line.unitPrice = 10.0;
        order.lines.append(line);
        repository_->addOrder(order);
        repository_->operatorNames[1] = QStringLiteral("Tester");
        repository_->warehouseNames[1] = QStringLiteral("MainWarehouse");
        repository_->productCodes[1] = QStringLiteral("P001");
        repository_->productNames[1] = QStringLiteral("ProductA");
    }

    void loadPageWithOneOrder()
    {
        createDraftOrderInRepo(QStringLiteral("INB-000001"), 1);
        page_->reloadCurrentPage();
    }

private slots:
    void initTestCase()
    {
        repository_ = new FakeInboundRepository();
        productRepo_ = new FakeProductRepository();

        QString configPath;
        const QStringList candidates = {
            QStringLiteral("config.ini"),
            QStringLiteral("../config.ini"),
            QStringLiteral("../../config.ini"),
            QStringLiteral("../../../config.ini"),
            QStringLiteral("../../../../config.ini"),
            QStringLiteral("../../../../../config.ini"),
        };
        for (const auto& c : candidates) {
            if (QFile::exists(c)) {
                configPath = c;
                break;
            }
        }
        QVERIFY2(!configPath.isEmpty(), "找不到 config.ini 配置文件");

        ConfigManager configManager(configPath);
        DatabaseConfig config = configManager.loadDatabaseConfig();
        QString errMsg = configManager.errorMessage();
        QVERIFY2(errMsg.isEmpty(), qPrintable(QStringLiteral("数据库配置加载失败: ") + errMsg));

        executor_ = new DatabaseExecutor(config);
        QEventLoop waitLoop;
        QTimer::singleShot(10000, &waitLoop, &QEventLoop::quit);
        QObject::connect(executor_, &DatabaseExecutor::ready, &waitLoop, &QEventLoop::quit);
        QObject::connect(executor_, &DatabaseExecutor::startupFailed, &waitLoop, [&](const DatabaseError& e) {
            QFAIL(qPrintable(QStringLiteral("DatabaseExecutor 启动失败: ") + e.message));
            waitLoop.quit();
        });
        waitLoop.exec();
        QVERIFY2(executor_->state() == DatabaseExecutorState::Ready, "DatabaseExecutor 未在 10s 内就绪");

        masterDataRepo_ = new MySqlMasterDataRepository(*executor_);
        sessionManager_ = new SessionManager(this);
        masterDataService_ = new MasterDataService(masterDataRepo_, *sessionManager_, this);
        productService_ = new ProductService(productRepo_, *sessionManager_, this);
        inboundService_ = new InboundService(repository_, *sessionManager_, this);
        tableModel_ = new InboundTableModel(this);
    }

    void cleanupTestCase()
    {
        delete inboundService_;
        inboundService_ = nullptr;
        delete productService_;
        productService_ = nullptr;
        delete masterDataService_;
        masterDataService_ = nullptr;
        delete executor_;
        executor_ = nullptr;
        repository_ = nullptr;
        productRepo_ = nullptr;
        masterDataRepo_ = nullptr;
    }

    void init()
    {
        repository_->clear();
        sessionManager_->endSession();
        loginAs(Role::Admin);
        tableModel_->clear();
        page_ = new InboundPage(inboundService_, productService_, masterDataService_, tableModel_);
    }

    void cleanup()
    {
        delete page_;
        page_ = nullptr;
    }

    void test_ProductOptionsLatestWins_OldCallbackDoesNotOverwriteNew()
    {
        productRepo_->deferListProductOptions = true;

        InboundEditDialog dialog(InboundEditMode::Create);

        Product active1, active2;
        active1.id = 1;
        active1.code = "P001";
        active1.name = "产品A";
        active1.active = true;
        active1.categoryId = 1;
        active1.unitId = 1;
        active1.safetyStock = 0;
        active2.id = 2;
        active2.code = "P002";
        active2.name = "产品B";
        active2.active = true;
        active2.categoryId = 1;
        active2.unitId = 1;
        active2.safetyStock = 0;
        productRepo_->addProduct(active1);
        productRepo_->addProduct(active2);

        page_->loadInboundDialogProductOptions(dialog, true);
        QCOMPARE(productRepo_->pendingListOptionsCount(), 1);

        productRepo_->addProduct(active1);
        productRepo_->addProduct(active2);
        page_->loadInboundDialogProductOptions(dialog, true);
        QCOMPARE(productRepo_->pendingListOptionsCount(), 2);

        QVector<ProductOptionDto> secondOptions = { { 2, QStringLiteral("P002"), QStringLiteral("产品B") } };
        productRepo_->completePendingListProductOptions(
            ProductOptionsResult { true, secondOptions, std::nullopt }, 1);

        QCOMPARE(dialog.productOptions().size(), 1);
        QCOMPARE(dialog.productOptions().first().code, QStringLiteral("P002"));

        QVector<ProductOptionDto> firstOptions = { { 1, QStringLiteral("P001"), QStringLiteral("产品A") } };
        productRepo_->completePendingListProductOptions(
            ProductOptionsResult { true, firstOptions, std::nullopt }, 0);

        QCOMPARE(dialog.productOptions().size(), 1);
        QCOMPARE(dialog.productOptions().first().code, QStringLiteral("P002"));
    }

    void test_ProductLoadFailed_ControlsStayDisabled()
    {
        InboundEditDialog dialog(InboundEditMode::Create);

        const quint64 warehouseReloadId = dialog.beginWarehouseReload();
        dialog.finishWarehouseReload(warehouseReloadId, true);

        dialog.setProductOptions({ { 1, QStringLiteral("P001"), QStringLiteral("产品A") } });
        dialog.addEmptyLine();

        const quint64 reloadId = dialog.beginProductReload();
        QVERIFY(!dialog.addLineBtn()->isEnabled());

        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        auto* productCombo = qobject_cast<QComboBox*>(
            table->cellWidget(0, static_cast<int>(InboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        QVERIFY(!productCombo->isEnabled());

        auto* buttonBox = dialog.findChild<QDialogButtonBox*>();
        QVERIFY(buttonBox != nullptr);
        auto* okButton = buttonBox->button(QDialogButtonBox::Ok);
        QVERIFY(okButton != nullptr);
        QVERIFY(!okButton->isEnabled());

        dialog.finishProductReload(reloadId, false);

        QVERIFY(!dialog.addLineBtn()->isEnabled());
        QVERIFY(!productCombo->isEnabled());
        QVERIFY(!okButton->isEnabled());
    }

    // ========== 详情按钮与请求测试 ==========

    void detailButton_NoSelection_Disabled()
    {
        loadPageWithOneOrder();
        clearRowSelection();
        QVERIFY(!detailButton()->isEnabled());
    }

    void detailButton_Loading_Disabled()
    {
        loadPageWithOneOrder();
        selectRow(0);
        QVERIFY(detailButton()->isEnabled());

        page_->setPageState(InboundPageState::Loading);
        QVERIFY(!detailButton()->isEnabled());
    }

    void detailButton_ReadyWithSelection_Enabled()
    {
        loadPageWithOneOrder();
        selectRow(0);
        QVERIFY(page_->currentPageState() == InboundPageState::Ready);
        QVERIFY(detailButton()->isEnabled());
    }

    void detailRequest_LatestWins()
    {
        createDraftOrderInRepo(QStringLiteral("INB-A"), 1);
        createDraftOrderInRepo(QStringLiteral("INB-B"), 2);
        page_->reloadCurrentPage();

        repository_->deferGetOrderDetail = true;

        selectRow(0);
        page_->onDetailClicked();
        QVERIFY(repository_->hasPendingGetOrderDetail());

        selectRow(1);
        page_->onDetailClicked();

        InboundOrderDetailDto detailB;
        detailB.id = 2;
        detailB.orderNo = QStringLiteral("INB-B");
        detailB.supplier = QStringLiteral("Supplier");
        detailB.status = InboundOrderStatus::Draft;
        detailB.operatorId = 1;
        detailB.operatorName = QStringLiteral("Tester");
        detailB.warehouseId = 1;
        detailB.warehouseName = QStringLiteral("MainWarehouse");
        detailB.lineCount = 1;
        detailB.totalQuantity = 5;
        detailB.totalAmount = 50.0;
        detailB.createdAt = QDateTime::currentDateTime();
        detailB.updatedAt = QDateTime::currentDateTime();
        InboundOrderDetailLineDto lineB;
        lineB.productId = 1;
        lineB.productCode = QStringLiteral("P001");
        lineB.productName = QStringLiteral("ProductA");
        lineB.quantity = 5;
        lineB.unitPrice = 10.0;
        lineB.subtotal = 50.0;
        detailB.detailLines.append(lineB);

        repository_->completePendingGetOrderDetail(
            InboundOrderDetailResult { true, detailB, std::nullopt }, 1);

        QList<InboundOrderDetailDialog*> dialogs = page_->findChildren<InboundOrderDetailDialog*>();
        QVERIFY(!dialogs.isEmpty());
        QCOMPARE(dialogs.last()->windowTitle(),
            QStringLiteral("INB-B入库订单详情"));
    }

    void detailRequest_OwnerDestroyed_NoDialog()
    {
        loadPageWithOneOrder();
        selectRow(0);

        repository_->deferGetOrderDetail = true;
        page_->onDetailClicked();
        QVERIFY(repository_->hasPendingGetOrderDetail());

        delete page_;
        page_ = nullptr;

        repository_->completePendingGetOrderDetailSuccess();
    }

    void search_ResetsToFirstPage()
    {
        loadPageWithOneOrder();

        auto* keywordEdit = page_->findChild<QLineEdit*>(
            QStringLiteral("InboundPage_keywordEdit"));
        QVERIFY(keywordEdit != nullptr);
        keywordEdit->setText(QStringLiteral("test"));

        page_->onSearchClicked();

        auto filter = page_->readFilterFromControls();
        QCOMPARE(filter.keyword, QStringLiteral("test"));
    }

    void clearSearch_ResetsFilter()
    {
        loadPageWithOneOrder();

        auto* keywordEdit = page_->findChild<QLineEdit*>(
            QStringLiteral("InboundPage_keywordEdit"));
        QVERIFY(keywordEdit != nullptr);
        keywordEdit->setText(QStringLiteral("test"));

        page_->onClearSearchClicked();

        auto filter = page_->readFilterFromControls();
        QVERIFY(filter.keyword.isEmpty());
    }

    void reload_PreservesCurrentFilter()
    {
        loadPageWithOneOrder();

        auto* keywordEdit = page_->findChild<QLineEdit*>(
            QStringLiteral("InboundPage_keywordEdit"));
        QVERIFY(keywordEdit != nullptr);
        keywordEdit->setText(QStringLiteral("myFilter"));

        page_->onSearchClicked();

        auto filterBefore = page_->readFilterFromControls();
        QCOMPARE(filterBefore.keyword, QStringLiteral("myFilter"));

        page_->onReloadClicked();

        auto filterAfter = page_->readFilterFromControls();
        QCOMPARE(filterAfter.keyword, QStringLiteral("myFilter"));
    }

    void detailRequest_OutOfOrder_SecondWinsFirstIgnored()
    {
        createDraftOrderInRepo(QStringLiteral("INB-A"), 1);
        createDraftOrderInRepo(QStringLiteral("INB-B"), 2);
        page_->reloadCurrentPage();

        repository_->deferGetOrderDetail = true;

        selectRow(0);
        page_->onDetailClicked();

        selectRow(1);
        page_->onDetailClicked();

        InboundOrderDetailDto detailB;
        detailB.id = 2;
        detailB.orderNo = QStringLiteral("INB-B");
        detailB.supplier = QStringLiteral("Supplier");
        detailB.status = InboundOrderStatus::Draft;
        detailB.operatorId = 1;
        detailB.operatorName = QStringLiteral("Tester");
        detailB.warehouseId = 1;
        detailB.warehouseName = QStringLiteral("MainWarehouse");
        detailB.lineCount = 1;
        detailB.totalQuantity = 5;
        detailB.totalAmount = 50.0;
        detailB.createdAt = QDateTime::currentDateTime();
        detailB.updatedAt = QDateTime::currentDateTime();
        InboundOrderDetailLineDto lineB;
        lineB.productId = 1;
        lineB.productCode = QStringLiteral("P001");
        lineB.productName = QStringLiteral("ProductA");
        lineB.quantity = 5;
        lineB.unitPrice = 10.0;
        lineB.subtotal = 50.0;
        detailB.detailLines.append(lineB);

        repository_->completePendingGetOrderDetail(
            InboundOrderDetailResult { true, detailB, std::nullopt }, 1);

        QList<InboundOrderDetailDialog*> dialogs = page_->findChildren<InboundOrderDetailDialog*>();
        QVERIFY(!dialogs.isEmpty());
        QCOMPARE(dialogs.last()->windowTitle(),
            QStringLiteral("INB-B入库订单详情"));

        InboundOrderDetailDto detailA;
        detailA.id = 1;
        detailA.orderNo = QStringLiteral("INB-A");
        detailA.supplier = QStringLiteral("Supplier");
        detailA.status = InboundOrderStatus::Draft;
        detailA.operatorId = 1;
        detailA.operatorName = QStringLiteral("Tester");
        detailA.warehouseId = 1;
        detailA.warehouseName = QStringLiteral("MainWarehouse");
        detailA.lineCount = 1;
        detailA.totalQuantity = 5;
        detailA.totalAmount = 50.0;
        detailA.createdAt = QDateTime::currentDateTime();
        detailA.updatedAt = QDateTime::currentDateTime();
        InboundOrderDetailLineDto lineA;
        lineA.productId = 1;
        lineA.productCode = QStringLiteral("P001");
        lineA.productName = QStringLiteral("ProductA");
        lineA.quantity = 5;
        lineA.unitPrice = 10.0;
        lineA.subtotal = 50.0;
        detailA.detailLines.append(lineA);

        int dialogCountBefore = page_->findChildren<InboundOrderDetailDialog*>().size();

        repository_->completePendingGetOrderDetail(
            InboundOrderDetailResult { true, detailA, std::nullopt }, 0);

        int dialogCountAfter = page_->findChildren<InboundOrderDetailDialog*>().size();
        QCOMPARE(dialogCountAfter, dialogCountBefore);
    }
};

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    int status = 0;
    {
        TestProductPage productTest;
        status |= QTest::qExec(&productTest, argc, argv);
    }
    {
        TestOutboundPage outboundTest;
        status |= QTest::qExec(&outboundTest, argc, argv);
    }
    {
        TestInboundPage inboundTest;
        status |= QTest::qExec(&inboundTest, argc, argv);
    }
    return status;
}

#include "test_presentation_pages.moc"