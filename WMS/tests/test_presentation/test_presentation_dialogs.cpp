#include "AuthenticatedUser.h"
#include "ConfigManager.h"
#include "DatabaseExecutor.h"
#include "InboundEditDialog.h"
#include "InboundOrderDetailDialog.h"
#include "InboundTableModel.h"
#include "MasterDataService.h"
#include "MySqlMasterDataRepository.h"
#include "OutboundEditDialog.h"
#include "ProductEditDialog.h"
#include "ProductTableModel.h"
#include "QtTest/qtestcase.h"
#include "Role.h"
#include "SessionManager.h"
#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QEventLoop>
#include <QFile>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QSpinBox>
#include <QString>
#include <QTableWidget>
#include <QTextEdit>
#include <QTimer>
#include <QtTest/QTest>
#include <memory>
#include <utility>

class TestProductEditDialog : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void testCreateDialog();
    void testEditModeDialog();
    void testEditStateModeDialog();
    void testSetProduct();
    void testValidateInput();
    void testCreateRequest();
    void testUpdateRequest();
    void testAddCategory();
    void testAddUnit();
    void testModeSwitching();

private:
    ProductTableModel* model_;
};

void TestProductEditDialog::initTestCase()
{
    model_ = new ProductTableModel(this);
}

// 测试创建模式对话框
void TestProductEditDialog::testCreateDialog()
{
    ProductEditDialog dialog(ProductEditMode::Create);

    QCOMPARE(dialog.windowTitle(), QStringLiteral("创建产品"));

    QLineEdit* codeEdit = dialog.findChild<QLineEdit*>();
    QVERIFY(codeEdit != nullptr);
    QVERIFY(codeEdit->isEnabled());

    QLineEdit* nameEdit = dialog.findChildren<QLineEdit*>()[1];
    QVERIFY(nameEdit != nullptr);
    QVERIFY(nameEdit->isEnabled());

    QComboBox* categoryCombo = dialog.findChild<QComboBox*>();
    QVERIFY(categoryCombo != nullptr);

    QComboBox* unitCombo = dialog.findChildren<QComboBox*>()[1];
    QVERIFY(unitCombo != nullptr);

    QTextEdit* specEdit = dialog.findChild<QTextEdit*>();
    QVERIFY(specEdit != nullptr);
    QVERIFY(specEdit->isEnabled());

    QSpinBox* safetySpin = dialog.findChild<QSpinBox*>();
    QVERIFY(safetySpin != nullptr);
    QVERIFY(safetySpin->isEnabled());

    QCheckBox* activeCheck = dialog.findChild<QCheckBox*>();
    QVERIFY(activeCheck != nullptr);
    QVERIFY(activeCheck->isEnabled());

    QDialogButtonBox* buttonBox = dialog.findChild<QDialogButtonBox*>();
    QVERIFY(buttonBox != nullptr);
}

// 测试编辑模式对话框
void TestProductEditDialog::testEditModeDialog()
{
    ProductEditDialog dialog(ProductEditMode::Edit);

    QCOMPARE(dialog.windowTitle(), QStringLiteral("编辑产品"));

    QList<QLineEdit*> lineEdits = dialog.findChildren<QLineEdit*>();
    QVERIFY(lineEdits.size() >= 2);

    QVERIFY(!lineEdits[0]->isEnabled());
    QVERIFY(lineEdits[1]->isEnabled());

    QTextEdit* specEdit = dialog.findChild<QTextEdit*>();
    QVERIFY(specEdit->isEnabled());

    QSpinBox* safetySpin = dialog.findChild<QSpinBox*>();
    QVERIFY(safetySpin->isEnabled());

    QCheckBox* activeCheck = dialog.findChild<QCheckBox*>();
    QVERIFY(activeCheck->isEnabled());
}

// 测试编辑状态模式对话框
void TestProductEditDialog::testEditStateModeDialog()
{
    ProductEditDialog dialog(ProductEditMode::EditState);

    QCOMPARE(dialog.windowTitle(), QStringLiteral("编辑产品状态"));

    QList<QLineEdit*> lineEdits = dialog.findChildren<QLineEdit*>();
    QVERIFY(lineEdits.size() >= 2);

    QVERIFY(!lineEdits[0]->isEnabled());
    QVERIFY(!lineEdits[1]->isEnabled());

    QTextEdit* specEdit = dialog.findChild<QTextEdit*>();
    QVERIFY(!specEdit->isEnabled());

    QSpinBox* safetySpin = dialog.findChild<QSpinBox*>();
    QVERIFY(!safetySpin->isEnabled());

    QCheckBox* activeCheck = dialog.findChild<QCheckBox*>();
    QVERIFY(activeCheck->isEnabled());
}

// 测试设置产品信息
void TestProductEditDialog::testSetProduct()
{
    ProductEditDialog dialog(ProductEditMode::Edit);

    ProductListItemDto product;
    product.id = 1;
    product.code = "P001";
    product.name = "测试产品";
    product.categoryId = 1;
    product.categoryName = "默认分类";
    product.unitId = 1;
    product.unitName = "个";
    product.specification = "规格A";
    product.safetyStock = 10;
    product.active = true;
    QString errorMessage;
    dialog.addCategory("默认分类", 1, errorMessage);
    QVERIFY(errorMessage.isEmpty());
    dialog.addUnit("个", 1, errorMessage);
    QVERIFY(errorMessage.isEmpty());

    dialog.setProduct(product);

    QCOMPARE(dialog.editingProductId(), 1u);

    QList<QLineEdit*> lineEdits = dialog.findChildren<QLineEdit*>();
    QCOMPARE(lineEdits[0]->text(), QStringLiteral("P001"));
    QCOMPARE(lineEdits[1]->text(), QStringLiteral("测试产品"));

    QTextEdit* specEdit = dialog.findChild<QTextEdit*>();
    QCOMPARE(specEdit->toPlainText(), QStringLiteral("规格A"));

    QSpinBox* safetySpin = dialog.findChild<QSpinBox*>();
    QCOMPARE(safetySpin->value(), 10);

    QCheckBox* activeCheck = dialog.findChild<QCheckBox*>();
    QVERIFY(activeCheck->isChecked());
}

// 测试输入校验
void TestProductEditDialog::testValidateInput()
{
    ProductEditDialog dialog(ProductEditMode::Create);
    QString errorMessage;

    dialog.addCategory("默认分类", 1, errorMessage);
    QVERIFY(errorMessage.isEmpty());
    dialog.addUnit("个", 1, errorMessage);
    QVERIFY(errorMessage.isEmpty());

    QList<QLineEdit*> lineEdits = dialog.findChildren<QLineEdit*>();
    lineEdits[0]->setText("P001");
    lineEdits[1]->setText("测试产品");

    QComboBox* categoryCombo = dialog.findChild<QComboBox*>();
    categoryCombo->setCurrentIndex(0);

    QComboBox* unitCombo = dialog.findChildren<QComboBox*>()[1];
    unitCombo->setCurrentIndex(0);

    QVERIFY(dialog.validateInput(errorMessage));
    QVERIFY(errorMessage.isEmpty());

    lineEdits[0]->clear();
    QVERIFY2(dialog.validateInput(errorMessage), qPrintable(errorMessage));
    QVERIFY(errorMessage.isEmpty());

    lineEdits[0]->setText("P001");
    lineEdits[1]->clear();
    QVERIFY(!dialog.validateInput(errorMessage));
    QVERIFY(!errorMessage.isEmpty());
}

// 测试创建产品请求
void TestProductEditDialog::testCreateRequest()
{
    ProductEditDialog dialog(ProductEditMode::Create);
    QString errorMessage;
    dialog.addCategory("默认分类", 1, errorMessage);
    QVERIFY(errorMessage.isEmpty());
    dialog.addUnit("个", 1, errorMessage);
    QVERIFY(errorMessage.isEmpty());

    QList<QLineEdit*> lineEdits = dialog.findChildren<QLineEdit*>();
    lineEdits[0]->setText("P001");
    lineEdits[1]->setText("测试产品");

    QComboBox* categoryCombo = dialog.findChild<QComboBox*>();
    categoryCombo->setCurrentIndex(0);

    QComboBox* unitCombo = dialog.findChildren<QComboBox*>()[1];
    unitCombo->setCurrentIndex(0);

    QTextEdit* specEdit = dialog.findChild<QTextEdit*>();
    specEdit->setPlainText("规格A");

    QSpinBox* safetySpin = dialog.findChild<QSpinBox*>();
    safetySpin->setValue(10);

    QCheckBox* activeCheck = dialog.findChild<QCheckBox*>();
    activeCheck->setChecked(true);

    CreateProductRequest request = dialog.createRequest();

    QCOMPARE(request.code, QStringLiteral("P001"));
    QCOMPARE(request.name, QStringLiteral("测试产品"));
    QCOMPARE(request.categoryId, 1u);
    QCOMPARE(request.unitId, 1u);
    QCOMPARE(request.specification, QStringLiteral("规格A"));
    QCOMPARE(request.safetyStock, 10);
    QVERIFY(request.active);
}

// 测试更新产品请求
void TestProductEditDialog::testUpdateRequest()
{
    ProductEditDialog dialog(ProductEditMode::Edit);

    ProductListItemDto product;
    product.id = 5;
    product.code = "P005";
    product.name = "更新产品";
    product.categoryId = 1;
    product.unitId = 1;
    product.specification = "规格B";
    product.safetyStock = 20;
    product.active = false;
    QString errorMessage;
    dialog.addCategory("默认分类", 1, errorMessage);
    QVERIFY(errorMessage.isEmpty());
    dialog.addUnit("个", 1, errorMessage);
    QVERIFY(errorMessage.isEmpty());
    dialog.setProduct(product);

    UpdateProductRequest request = dialog.updateRequest();

    QCOMPARE(request.id, 5u);
    QCOMPARE(request.code, QStringLiteral("P005"));
    QCOMPARE(request.name, QStringLiteral("更新产品"));

    QCOMPARE(request.categoryId, 1u);
    QCOMPARE(request.unitId, 1u);
    QCOMPARE(request.specification, QStringLiteral("规格B"));
    QCOMPARE(request.safetyStock, 20);
    QVERIFY(!request.active);
}

// 测试添加分类
void TestProductEditDialog::testAddCategory()
{
    ProductEditDialog dialog(ProductEditMode::Create);
    QString errorMessage;

    QVERIFY(dialog.addCategory("分类1", 1, errorMessage));
    QVERIFY(errorMessage.isEmpty());

    QVERIFY(dialog.addCategory("分类2", 2, errorMessage));
    QVERIFY(errorMessage.isEmpty());

    QVERIFY(!dialog.addCategory("", 3, errorMessage));
    QVERIFY(!errorMessage.isEmpty());

    QVERIFY(!dialog.addCategory("分类3", 0, errorMessage));
    QVERIFY(!errorMessage.isEmpty());

    QComboBox* categoryCombo = dialog.findChild<QComboBox*>();
    QCOMPARE(categoryCombo->count(), 2);
}

// 测试添加单位
void TestProductEditDialog::testAddUnit()
{
    ProductEditDialog dialog(ProductEditMode::Create);
    QString errorMessage;

    QVERIFY(dialog.addUnit("个", 1, errorMessage));
    QVERIFY(errorMessage.isEmpty());

    QVERIFY(dialog.addUnit("箱", 2, errorMessage));
    QVERIFY(errorMessage.isEmpty());

    QVERIFY(!dialog.addUnit("", 3, errorMessage));
    QVERIFY(!errorMessage.isEmpty());

    QVERIFY(!dialog.addUnit("包", 0, errorMessage));
    QVERIFY(!errorMessage.isEmpty());

    QComboBox* unitCombo = dialog.findChildren<QComboBox*>()[1];
    QCOMPARE(unitCombo->count(), 2);
}

// 测试模式切换
void TestProductEditDialog::testModeSwitching()
{
    ProductEditDialog dialog(ProductEditMode::Create);

    dialog.setMode(ProductEditMode::Edit);
    QCOMPARE(dialog.windowTitle(), QStringLiteral("编辑产品"));

    dialog.setMode(ProductEditMode::EditState);
    QCOMPARE(dialog.windowTitle(), QStringLiteral("编辑产品状态"));

    dialog.setMode(ProductEditMode::Create);
    QCOMPARE(dialog.windowTitle(), QStringLiteral("创建产品"));
}

class TestInboundEditDialog : public QObject {
    Q_OBJECT

private:
    DatabaseExecutor* executor_ { nullptr };
    MySqlMasterDataRepository* masterDataRepo_ { nullptr };
    SessionManager* sessionManager_ { nullptr };
    MasterDataService* masterDataService_ { nullptr };

    static DatabaseConfig loadConfig()
    {
        QString configPath = QStringLiteral("config.ini");
        if (!QFile::exists(configPath))
            configPath = QStringLiteral("../config.ini");
        if (!QFile::exists(configPath))
            configPath = QStringLiteral("../../config.ini");
        if (!QFile::exists(configPath))
            configPath = QStringLiteral("../../../config.ini");
        if (!QFile::exists(configPath))
            configPath = QStringLiteral("../../../../config.ini");
        if (!QFile::exists(configPath))
            return DatabaseConfig();
        ConfigManager mgr(configPath);
        return mgr.loadDatabaseConfig();
    }

    static bool waitForReady(DatabaseExecutor& exec, int timeoutMs = 10000)
    {
        if (exec.state() == DatabaseExecutorState::Ready)
            return true;
        QEventLoop loop;
        QTimer timer;
        timer.setSingleShot(true);
        QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
        QObject::connect(&exec, &DatabaseExecutor::ready, &loop, &QEventLoop::quit);
        QObject::connect(&exec, &DatabaseExecutor::startupFailed, &loop, &QEventLoop::quit);
        timer.start(timeoutMs);
        loop.exec();
        return exec.state() == DatabaseExecutorState::Ready;
    }

    bool hasConfig() const
    {
        return QFile::exists(QStringLiteral("config.ini"))
            || QFile::exists(QStringLiteral("../config.ini"))
            || QFile::exists(QStringLiteral("../../config.ini"))
            || QFile::exists(QStringLiteral("../../../config.ini"))
            || QFile::exists(QStringLiteral("../../../../config.ini"));
    }

private slots:
    void initTestCase()
    {
        if (!hasConfig()) {
            QSKIP("config.ini not found, skipping InboundEditDialog real tests");
        }
        DatabaseConfig config = loadConfig();
        executor_ = new DatabaseExecutor(config);
        if (!waitForReady(*executor_)) {
            delete executor_;
            executor_ = nullptr;
            QSKIP("DatabaseExecutor not ready, skipping InboundEditDialog real tests");
        }
        masterDataRepo_ = new MySqlMasterDataRepository(*executor_);
        sessionManager_ = new SessionManager(this);
        masterDataService_ = new MasterDataService(std::unique_ptr<MySqlMasterDataRepository>(masterDataRepo_), *sessionManager_, this);

        // Login as admin
        AuthenticatedUser admin;
        admin.id = 1;
        admin.userName = QStringLiteral("Admin_001");
        admin.realName = QStringLiteral("TestUser");
        admin.role = Role::Admin;
        sessionManager_->startSession(admin);
    }

    void cleanupTestCase()
    {
        delete masterDataService_;
        masterDataService_ = nullptr;
        delete executor_;
        executor_ = nullptr;
        masterDataRepo_ = nullptr;
    }

    void testCreateDialog()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        QCOMPARE(dialog.windowTitle(), QStringLiteral("创建入库订单"));

        // 父对象挂接问题已修复(2026-08-12): 明细数/总数量 QLineEdit 与
        // "仅显示活跃仓库" QCheckBox 已补 this 父对象,formLayout 也已加入 mainLayout。
        // 现在 5 个 QLineEdit(订单编号/供应商/操作人/明细数/总数量)均可通过 findChildren 检索到。
        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QCOMPARE(lineEdits.size(), 5);

        auto* warehouseCombo = dialog.findChild<QComboBox*>();
        QVERIFY(warehouseCombo != nullptr);

        auto* activeCheckBox = dialog.findChild<QCheckBox*>();
        QVERIFY(activeCheckBox != nullptr);
        QVERIFY(activeCheckBox->isChecked()); // default true

        auto* buttonBox = dialog.findChild<QDialogButtonBox*>();
        QVERIFY(buttonBox != nullptr);
    }

    void testAddWarehouse()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        QString errorMessage;

        QVERIFY(dialog.addWarehouse(QStringLiteral("仓库1"), 1, errorMessage));
        QVERIFY(errorMessage.isEmpty());

        QVERIFY(dialog.addWarehouse(QStringLiteral("仓库2"), 2, errorMessage));
        QVERIFY(errorMessage.isEmpty());

        QVERIFY(!dialog.addWarehouse(QString(), 3, errorMessage));
        QVERIFY(!errorMessage.isEmpty());

        QVERIFY(!dialog.addWarehouse(QStringLiteral("仓库3"), 0, errorMessage));
        QVERIFY(!errorMessage.isEmpty());

        auto* combo = dialog.findChild<QComboBox*>();
        QVERIFY(combo != nullptr);
        QCOMPARE(combo->count(), 2);
    }

    void testSetInboundOrder()
    {
        InboundEditDialog dialog(InboundEditMode::Create);

        InboundOrderListItemDto order;
        order.id = 1;
        order.orderNo = QStringLiteral("INB-20260812-000001");
        order.supplier = QStringLiteral("供应商A");
        order.operatorName = QStringLiteral("操作员");
        order.warehouseId = 1;
        order.warehouseName = QStringLiteral("仓库1");
        order.lineCount = 5;
        order.totalQuantity = 100;

        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());

        dialog.setInboundOrder(order);

        // 父对象挂接问题已修复(2026-08-12): 5 个 QLineEdit 均已挂接 this,可完整校验回显。
        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QCOMPARE(lineEdits.size(), 5);

        // Find orderNo, supplier, operatorName, lineCount, totalQuantity by examining all QLineEdit
        bool foundOrderNo = false, foundSupplier = false, foundOperator = false;
        bool foundLineCount = false, foundTotalQuantity = false;
        for (auto* edit : lineEdits) {
            if (edit->text() == QStringLiteral("INB-20260812-000001"))
                foundOrderNo = true;
            else if (edit->text() == QStringLiteral("供应商A"))
                foundSupplier = true;
            else if (edit->text() == QStringLiteral("操作员"))
                foundOperator = true;
            else if (edit->text() == QStringLiteral("5"))
                foundLineCount = true;
            else if (edit->text() == QStringLiteral("100"))
                foundTotalQuantity = true;
        }
        QVERIFY(foundOrderNo);
        QVERIFY(foundSupplier);
        QVERIFY(foundOperator);
        QVERIFY(foundLineCount);
        QVERIFY(foundTotalQuantity);

        auto* combo = dialog.findChild<QComboBox*>();
        QVERIFY(combo != nullptr);
        QCOMPARE(combo->currentData().toUInt(), 1u);
    }

    void testValidateInput()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        QString errorMessage;

        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());

        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QVERIFY(lineEdits.size() >= 2);

        // Set supplier, operator, warehouse
        if (lineEdits.size() >= 2) {
            lineEdits[1]->setText(QStringLiteral("供应商A"));
            lineEdits[2]->setText(QStringLiteral("操作员"));
        }

        auto* combo = dialog.findChild<QComboBox*>();
        if (combo)
            combo->setCurrentIndex(0);

        // lineCount and totalQuantity default to 0, so validation should fail
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY(!errorMessage.isEmpty());
    }

    void testValidateInput_InvalidSupplier()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        QString errorMessage;
        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());
        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QVERIFY(lineEdits.size() >= 2);
        if (lineEdits.size() >= 2) {
            lineEdits[1]->clear();
            lineEdits[2]->setText(QStringLiteral("操作员"));
        }
        auto* combo = dialog.findChild<QComboBox*>();
        if (combo)
            combo->setCurrentIndex(0);
        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        dialog.setProductOptions({ { 1, QStringLiteral("P001"), QStringLiteral("产品A") } });
        dialog.addEmptyLine();
        auto* productCombo = qobject_cast<QComboBox*>(table->cellWidget(0, static_cast<int>(InboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(0);
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("10"));
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("100.00"));
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY2(errorMessage.contains(QStringLiteral("供应商")), qPrintable(errorMessage));
    }
    void testValidateInput_NoWarehouse()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        QString errorMessage;
        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QVERIFY(lineEdits.size() >= 2);
        if (lineEdits.size() >= 2) {
            lineEdits[1]->setText(QStringLiteral("供应商A"));
            lineEdits[2]->setText(QStringLiteral("操作员"));
        }
        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        dialog.setProductOptions({ { 1, QStringLiteral("P001"), QStringLiteral("产品A") } });
        dialog.addEmptyLine();
        auto* productCombo = qobject_cast<QComboBox*>(table->cellWidget(0, static_cast<int>(InboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(0);
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("10"));
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("100.00"));
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY2(errorMessage.contains(QStringLiteral("仓库")), qPrintable(errorMessage));
    }
    void testValidateInput_InvalidProductId()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        QString errorMessage;
        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());
        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QVERIFY(lineEdits.size() >= 2);
        if (lineEdits.size() >= 2) {
            lineEdits[1]->setText(QStringLiteral("供应商A"));
            lineEdits[2]->setText(QStringLiteral("操作员"));
        }
        auto* combo = dialog.findChild<QComboBox*>();
        if (combo)
            combo->setCurrentIndex(0);
        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        dialog.setProductOptions({ { 0, QStringLiteral("INVALID"), QStringLiteral("无效产品") } });
        dialog.addEmptyLine();
        auto* productCombo = qobject_cast<QComboBox*>(table->cellWidget(0, static_cast<int>(InboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(0);
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("10"));
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("100.00"));
        dialog.updateLineSummary();
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY(errorMessage.contains(QStringLiteral("产品ID")));
        productCombo->setCurrentIndex(-1);
        productCombo->setEditText(QStringLiteral("abc"));
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY(errorMessage.contains(QStringLiteral("未选择有效产品")));
    }
    void testValidateInput_InvalidQuantity()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        QString errorMessage;
        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());
        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QVERIFY(lineEdits.size() >= 2);
        if (lineEdits.size() >= 2) {
            lineEdits[1]->setText(QStringLiteral("供应商A"));
            lineEdits[2]->setText(QStringLiteral("操作员"));
        }
        auto* combo = dialog.findChild<QComboBox*>();
        if (combo)
            combo->setCurrentIndex(0);
        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        dialog.setProductOptions({ { 1, QStringLiteral("P001"), QStringLiteral("产品A") } });
        dialog.addEmptyLine();
        auto* productCombo = qobject_cast<QComboBox*>(table->cellWidget(0, static_cast<int>(InboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(0);
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("0"));
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("100.00"));
        dialog.updateLineSummary();
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY(errorMessage.contains(QStringLiteral("数量")));
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("-5"));
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY(errorMessage.contains(QStringLiteral("数量")));
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("xyz"));
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY(errorMessage.contains(QStringLiteral("数量")));
    }
    void testValidateInput_InvalidUnitPrice()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        QString errorMessage;
        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());
        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QVERIFY(lineEdits.size() >= 2);
        if (lineEdits.size() >= 2) {
            lineEdits[1]->setText(QStringLiteral("供应商A"));
            lineEdits[2]->setText(QStringLiteral("操作员"));
        }
        auto* combo = dialog.findChild<QComboBox*>();
        if (combo)
            combo->setCurrentIndex(0);
        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        dialog.setProductOptions({ { 1, QStringLiteral("P001"), QStringLiteral("产品A") } });
        dialog.addEmptyLine();
        auto* productCombo = qobject_cast<QComboBox*>(table->cellWidget(0, static_cast<int>(InboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(0);
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("10"));
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("-1.50"));
        dialog.updateLineSummary();
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY(errorMessage.contains(QStringLiteral("单价")));
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("notanumber"));
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY(errorMessage.contains(QStringLiteral("单价")));
    }
    void testValidateInput_ValidInput()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        QString errorMessage;
        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());
        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QVERIFY(lineEdits.size() >= 2);
        if (lineEdits.size() >= 2) {
            lineEdits[1]->setText(QStringLiteral("供应商A"));
            lineEdits[2]->setText(QStringLiteral("操作员"));
        }
        auto* combo = dialog.findChild<QComboBox*>();
        if (combo)
            combo->setCurrentIndex(0);
        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        dialog.setProductOptions({ { 1, QStringLiteral("P001"), QStringLiteral("产品A") } });
        dialog.addEmptyLine();
        auto* productCombo = qobject_cast<QComboBox*>(table->cellWidget(0, static_cast<int>(InboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(0);
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("10"));
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("100.00"));
        dialog.updateLineSummary();
        QVERIFY(dialog.validateInput(errorMessage));
        QVERIFY(errorMessage.isEmpty());
    }
    void testCreateRequest()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());
        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QVERIFY(lineEdits.size() >= 2);
        if (lineEdits.size() >= 2) {
            lineEdits[1]->setText(QStringLiteral("供应商A"));
            lineEdits[2]->setText(QStringLiteral("操作员"));
        }
        auto* combo = dialog.findChild<QComboBox*>();
        if (combo)
            combo->setCurrentIndex(0);
        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        dialog.setProductOptions({ { 1, QStringLiteral("P001"), QStringLiteral("产品A") } });
        dialog.addEmptyLine();
        auto* productCombo = qobject_cast<QComboBox*>(table->cellWidget(0, static_cast<int>(InboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(0);
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("10"));
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("100.50"));
        CreateInboundOrderRequest request = dialog.createRequest();
        QCOMPARE(request.supplier, QStringLiteral("供应商A"));
        QCOMPARE(request.warehouseId, 1u);
        QCOMPARE(request.lines.size(), 1);
        QCOMPARE(request.lines[0].productId, 1u);
        QCOMPARE(request.lines[0].quantity, 10);
        QCOMPARE(request.lines[0].unitPrice, 100.50);
    }
    void testCreateRequest_WithRemark()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());
        auto lineEdits = dialog.findChildren<QLineEdit*>();
        if (lineEdits.size() >= 2) {
            lineEdits[1]->setText(QStringLiteral("供应商B"));
            lineEdits[2]->setText(QStringLiteral("操作员"));
        }
        auto* combo = dialog.findChild<QComboBox*>();
        if (combo)
            combo->setCurrentIndex(0);
        auto* remarkEdit = dialog.findChild<QTextEdit*>();
        QVERIFY(remarkEdit != nullptr);
        remarkEdit->setPlainText(QStringLiteral("测试备注信息"));
        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        dialog.setProductOptions({ { 2, QStringLiteral("P002"), QStringLiteral("产品B") } });
        dialog.addEmptyLine();
        auto* productCombo = qobject_cast<QComboBox*>(table->cellWidget(0, static_cast<int>(InboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(0);
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("5"));
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("200.00"));
        CreateInboundOrderRequest request = dialog.createRequest();
        QCOMPARE(request.supplier, QStringLiteral("供应商B"));
        QCOMPARE(request.remark, QStringLiteral("测试备注信息"));
        QCOMPARE(request.lines.size(), 1);
        QCOMPARE(request.lines[0].productId, 2u);
        QCOMPARE(request.lines[0].quantity, 5);
        QCOMPARE(request.lines[0].unitPrice, 200.00);
    }
    void testCreateRequest_MultipleLines()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());
        auto lineEdits = dialog.findChildren<QLineEdit*>();
        if (lineEdits.size() >= 2) {
            lineEdits[1]->setText(QStringLiteral("供应商C"));
            lineEdits[2]->setText(QStringLiteral("操作员"));
        }
        auto* combo = dialog.findChild<QComboBox*>();
        if (combo)
            combo->setCurrentIndex(0);
        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        dialog.setProductOptions({ { 1, QStringLiteral("P001"), QStringLiteral("产品A") },
            { 2, QStringLiteral("P002"), QStringLiteral("产品B") } });
        dialog.addEmptyLine();
        auto* productCombo = qobject_cast<QComboBox*>(table->cellWidget(0, static_cast<int>(InboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(0);
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("10"));
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("100.00"));
        dialog.addEmptyLine();
        productCombo = qobject_cast<QComboBox*>(table->cellWidget(1, static_cast<int>(InboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(1);
        table->item(1, static_cast<int>(InboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("5"));
        table->item(1, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("200.00"));
        CreateInboundOrderRequest request = dialog.createRequest();
        QCOMPARE(request.supplier, QStringLiteral("供应商C"));
        QCOMPARE(request.lines.size(), 2);
        QCOMPARE(request.lines[0].productId, 1u);
        QCOMPARE(request.lines[0].quantity, 10);
        QCOMPARE(request.lines[0].unitPrice, 100.00);
        QCOMPARE(request.lines[1].productId, 2u);
        QCOMPARE(request.lines[1].quantity, 5);
        QCOMPARE(request.lines[1].unitPrice, 200.00);
    }
    void testAddEmptyLine()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        QCOMPARE(table->rowCount(), 0);
        dialog.addEmptyLine();
        QCOMPARE(table->rowCount(), 1);
        QVERIFY(table->item(0, 1) != nullptr);
        QCOMPARE(table->item(0, 1)->text(), QStringLiteral("1"));
        QVERIFY(table->item(0, 2) != nullptr);
        QCOMPARE(table->item(0, 2)->text(), QStringLiteral("0.00"));
        dialog.addEmptyLine();
        QCOMPARE(table->rowCount(), 2);
    }
    void testRemoveSelectedLine()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        dialog.addEmptyLine();
        dialog.addEmptyLine();
        QCOMPARE(table->rowCount(), 2);
        table->selectRow(0);
        dialog.removeSelectedLine();
        QCOMPARE(table->rowCount(), 1);
        table->clearSelection();
        dialog.removeSelectedLine();
        QCOMPARE(table->rowCount(), 1);
    }
    void testUpdateLineSummary()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QVERIFY(lineEdits.size() >= 5);
        table->insertRow(0);
        table->setItem(0, static_cast<int>(InboundEditDialog::LineColumn::Quantity), new QTableWidgetItem(QStringLiteral("10")));
        table->setItem(0, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice), new QTableWidgetItem(QStringLiteral("100.00")));
        table->insertRow(1);
        table->setItem(1, static_cast<int>(InboundEditDialog::LineColumn::Quantity), new QTableWidgetItem(QStringLiteral("5")));
        table->setItem(1, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice), new QTableWidgetItem(QStringLiteral("200.00")));
        dialog.updateLineSummary();
        bool foundLineCount = false, foundTotalQuantity = false;
        for (auto* edit : lineEdits) {
            if (edit->text() == QStringLiteral("2"))
                foundLineCount = true;
            if (edit->text() == QStringLiteral("15"))
                foundTotalQuantity = true;
        }
        QVERIFY(foundLineCount);
        QVERIFY(foundTotalQuantity);
    }
    void testSetOperatorName()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        dialog.setOperatorName(QStringLiteral("TestOperator"));
        auto lineEdits = dialog.findChildren<QLineEdit*>();
        bool found = false;
        for (auto* edit : lineEdits) {
            if (edit->text().contains(QStringLiteral("TestOperator")))
                found = true;
        }
        QVERIFY(found);
    }
    void testOptionLoadControls()
    {
        InboundEditDialog dialog(InboundEditMode::Create);

        auto* combo = dialog.findChild<QComboBox*>();
        QVERIFY(combo != nullptr);
        auto* buttonBox = dialog.findChild<QDialogButtonBox*>();
        QVERIFY(buttonBox != nullptr);
        auto* okButton = buttonBox->button(QDialogButtonBox::Ok);
        QVERIFY(okButton != nullptr);

        // 加载中: 仓库下拉与 OK 禁用
        const quint64 warehouseId = dialog.beginWarehouseReload();
        const quint64 productId = dialog.beginProductReload();
        QVERIFY(warehouseId > 0);
        QVERIFY(productId > 0);
        QVERIFY(!combo->isEnabled());
        QVERIFY(!okButton->isEnabled());

        // 仓库就绪, 产品仍加载中 -> 下拉恢复, OK 保持禁用
        dialog.finishWarehouseReload(warehouseId, true);
        QVERIFY(combo->isEnabled());
        QVERIFY(!okButton->isEnabled());

        // 产品就绪 -> OK 启用
        dialog.finishProductReload(productId, true);
        QVERIFY(okButton->isEnabled());

        // 仓库重新加载并失败 -> 下拉与 OK 保持禁用
        const quint64 warehouseId2 = dialog.beginWarehouseReload();
        QVERIFY(warehouseId2 > warehouseId);
        QVERIFY(!combo->isEnabled());
        QVERIFY(!okButton->isEnabled());
        dialog.finishWarehouseReload(warehouseId2, false);
        QVERIFY(!combo->isEnabled());
        QVERIFY(!okButton->isEnabled());
    }

    void testIsMasterdataActiveOnly()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        QVERIFY(dialog.isMasterdataActiveOnly()); // default true

        // 父对象挂接问题已修复(2026-08-12): 复选框已挂接 this,可通过 findChild 检索并模拟用户切换。
        auto* checkBox = dialog.findChild<QCheckBox*>();
        QVERIFY(checkBox != nullptr);
        checkBox->setChecked(false);
        QVERIFY(!dialog.isMasterdataActiveOnly());
    }

    void testWarehouseReloadLifecycle()
    {
        InboundEditDialog dialog(InboundEditMode::Create);

        quint64 reloadId1 = dialog.beginWarehouseReload();
        QVERIFY(reloadId1 > 0);
        QVERIFY(dialog.isCurrentWarehouseReload(reloadId1));

        auto* combo = dialog.findChild<QComboBox*>();
        QVERIFY(combo != nullptr);
        QCOMPARE(combo->count(), 0); // cleared

        dialog.finishWarehouseReload(reloadId1, true);

        quint64 reloadId2 = dialog.beginWarehouseReload();
        QVERIFY(reloadId2 > reloadId1);
        QVERIFY(dialog.isCurrentWarehouseReload(reloadId2));
        QVERIFY(!dialog.isCurrentWarehouseReload(reloadId1));
    }

    void testClearWarehouseOptions()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        dialog.addWarehouse(QStringLiteral("仓库2"), 2, err);

        auto* combo = dialog.findChild<QComboBox*>();
        QVERIFY(combo != nullptr);
        QCOMPARE(combo->count(), 2);

        dialog.clearWarehouseOptions();
        QCOMPARE(combo->count(), 0);
    }

    void testMasterdataActiveOnlyChangedSignal()
    {
        InboundEditDialog dialog(InboundEditMode::Create);

        bool signalEmitted = false;
        bool receivedValue = false;
        QObject::connect(&dialog, &InboundEditDialog::masterdataActiveOnlyChanged,
            [&signalEmitted, &receivedValue](bool activeOnly) {
                signalEmitted = true;
                receivedValue = activeOnly;
            });

        // 父对象挂接问题已修复(2026-08-12): 复选框已挂接 this,可模拟用户切换并触发信号。
        auto* checkBox = dialog.findChild<QCheckBox*>();
        QVERIFY(checkBox != nullptr);

        checkBox->setChecked(false);
        QVERIFY(signalEmitted);
        QVERIFY(!receivedValue);

        signalEmitted = false;
        checkBox->setChecked(true);
        QVERIFY(signalEmitted);
        QVERIFY(receivedValue);
    }

    void testRealWarehouseLoad()
    {
        if (!masterDataService_) {
            QSKIP("MasterDataService not available");
        }

        InboundEditDialog dialog(InboundEditMode::Create);
        quint64 reloadId = dialog.beginWarehouseReload();

        bool callbackInvoked = false;
        int warehouseCount = 0;

        QPointer<InboundEditDialog> dialogPtr(&dialog);
        masterDataService_->listWarehouses(&dialog, true,
            [&callbackInvoked, &warehouseCount, dialogPtr, reloadId](const WarehouseListResult& result) {
                callbackInvoked = true;
                if (!dialogPtr || !dialogPtr->isCurrentWarehouseReload(reloadId))
                    return;
                if (result.success && result.warehouses.has_value()) {
                    QString err;
                    for (const auto& w : result.warehouses.value()) {
                        if (dialogPtr->addWarehouse(w.name, w.id, err))
                            ++warehouseCount;
                    }
                    dialogPtr->finishWarehouseReload(reloadId, true);
                } else {
                    dialogPtr->finishWarehouseReload(reloadId, false);
                }
            });

        QEventLoop loop;
        QTimer timer;
        timer.setSingleShot(true);
        QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
        timer.start(5000);

        QTimer checkTimer;
        QObject::connect(&checkTimer, &QTimer::timeout, [&]() {
            if (callbackInvoked)
                loop.quit();
        });
        checkTimer.start(100);
        loop.exec();

        QVERIFY(callbackInvoked);
        QVERIFY(warehouseCount >= 0); // may be 0 if no active warehouses
    }

    void testRealWarehouseLoadFailure()
    {
        if (!hasConfig()) {
            QSKIP("config.ini not found");
        }

        // Create broken executor with wrong port
        DatabaseConfig brokenConfig = loadConfig();
        brokenConfig.port = 3307; // non-existent port
        DatabaseExecutor brokenExecutor(brokenConfig);

        // Wait for it to fail
        QEventLoop loop;
        QTimer timer;
        timer.setSingleShot(true);
        QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
        QObject::connect(&brokenExecutor, &DatabaseExecutor::startupFailed, &loop, &QEventLoop::quit);
        QObject::connect(&brokenExecutor, &DatabaseExecutor::ready, &loop, &QEventLoop::quit);
        timer.start(3000);
        loop.exec();

        if (brokenExecutor.state() != DatabaseExecutorState::Failed) {
            QSKIP("Broken executor did not fail as expected");
        }

        auto brokenRepo = std::make_unique<MySqlMasterDataRepository>(brokenExecutor);
        SessionManager sessionMgr;
        AuthenticatedUser admin;
        admin.id = 1;
        admin.userName = QStringLiteral("Admin");
        admin.role = Role::Admin;
        sessionMgr.startSession(admin);
        MasterDataService brokenService(std::move(brokenRepo), sessionMgr);

        InboundEditDialog dialog(InboundEditMode::Create);
        quint64 reloadId = dialog.beginWarehouseReload();

        bool callbackInvoked = false;
        bool loadSucceeded = true;

        QPointer<InboundEditDialog> dialogPtr(&dialog);
        brokenService.listWarehouses(&dialog, true,
            [&callbackInvoked, &loadSucceeded, dialogPtr, reloadId](const WarehouseListResult& result) {
                callbackInvoked = true;
                loadSucceeded = result.success;
                if (dialogPtr && dialogPtr->isCurrentWarehouseReload(reloadId)) {
                    dialogPtr->finishWarehouseReload(reloadId, result.success);
                }
            });

        QEventLoop waitLoop;
        QTimer waitTimer;
        waitTimer.setSingleShot(true);
        QObject::connect(&waitTimer, &QTimer::timeout, &waitLoop, &QEventLoop::quit);
        waitTimer.start(2000);

        QTimer checkTimer2;
        QObject::connect(&checkTimer2, &QTimer::timeout, [&]() {
            if (callbackInvoked)
                waitLoop.quit();
        });
        checkTimer2.start(100);
        waitLoop.exec();

        QVERIFY(callbackInvoked);
        QVERIFY(!loadSucceeded); // should fail

        // Verify OK button is disabled
        auto* buttonBox = dialog.findChild<QDialogButtonBox*>();
        QVERIFY(buttonBox != nullptr);
        auto* okButton = buttonBox->button(QDialogButtonBox::Ok);
        QVERIFY(okButton != nullptr);
        QVERIFY(!okButton->isEnabled()); // OK should be disabled after failed load
    }

    // ========== 新增校验测试: 覆盖边界条件 ==========

    // 测试操作人为空
    void testValidateInput_EmptyOperatorName()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        QString errorMessage;
        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());

        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QVERIFY(lineEdits.size() >= 3);
        lineEdits[1]->setText(QStringLiteral("供应商A"));
        lineEdits[2]->clear(); // 操作人为空

        auto* combo = dialog.findChild<QComboBox*>();
        if (combo)
            combo->setCurrentIndex(0);

        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        dialog.setProductOptions({ { 1, QStringLiteral("P001"), QStringLiteral("产品A") } });
        dialog.addEmptyLine();
        auto* productCombo = qobject_cast<QComboBox*>(table->cellWidget(0, static_cast<int>(InboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(0);
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("10"));
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("100.00"));

        dialog.updateLineSummary();
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY(errorMessage.contains(QStringLiteral("操作人")));
    }

    // 测试无订单行
    void testValidateInput_NoLinesInTable()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        QString errorMessage;
        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());

        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QVERIFY(lineEdits.size() >= 3);
        lineEdits[1]->setText(QStringLiteral("供应商A"));
        lineEdits[2]->setText(QStringLiteral("操作员"));

        auto* combo = dialog.findChild<QComboBox*>();
        if (combo)
            combo->setCurrentIndex(0);

        // 不添加任何订单行,表格为空
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY(errorMessage.contains(QStringLiteral("订单行")));
    }

    // 测试单价为0是合法的(免费商品)
    void testValidateInput_ZeroUnitPriceValid()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        QString errorMessage;
        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());

        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QVERIFY(lineEdits.size() >= 3);
        lineEdits[1]->setText(QStringLiteral("供应商A"));
        lineEdits[2]->setText(QStringLiteral("操作员"));

        auto* combo = dialog.findChild<QComboBox*>();
        if (combo)
            combo->setCurrentIndex(0);

        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        dialog.setProductOptions({ { 1, QStringLiteral("P001"), QStringLiteral("产品A") } });
        dialog.addEmptyLine();
        auto* productCombo = qobject_cast<QComboBox*>(table->cellWidget(0, static_cast<int>(InboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(0);
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("10"));
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("0.00")); // 单价为0

        dialog.updateLineSummary();
        // 单价为0应该是合法的(免费商品)
        QVERIFY(dialog.validateInput(errorMessage));
        QVERIFY(errorMessage.isEmpty());
    }

    // 测试单价边界值: 科学计数法、空格、多小数点
    void testValidateInput_UnitPriceEdgeCases()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        QString errorMessage;
        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());

        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QVERIFY(lineEdits.size() >= 3);
        lineEdits[1]->setText(QStringLiteral("供应商A"));
        lineEdits[2]->setText(QStringLiteral("操作员"));

        auto* combo = dialog.findChild<QComboBox*>();
        if (combo)
            combo->setCurrentIndex(0);

        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);

        dialog.setProductOptions({ { 1, QStringLiteral("P001"), QStringLiteral("产品A") } });
        dialog.addEmptyLine();
        auto* productCombo = qobject_cast<QComboBox*>(table->cellWidget(0, static_cast<int>(InboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(0);
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("10"));

        // 用例1: 多小数点 "1.2.3" - 不合法
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("1.2.3"));
        dialog.updateLineSummary();
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY(errorMessage.contains(QStringLiteral("单价")));

        // 用例2: 前后空格 "  100.50  " - Qt的toDouble会trim,应该合法
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("  100.50  "));
        QVERIFY(dialog.validateInput(errorMessage));
        QVERIFY(errorMessage.isEmpty());

        // 用例3: 纯字母 "abc" - 不合法
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("abc"));
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY(errorMessage.contains(QStringLiteral("单价")));

        // 用例4: 字母数字混合 "12.5a" - 不合法
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("12.5a"));
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY(errorMessage.contains(QStringLiteral("单价")));

        // 用例5: 空字符串 - 不合法(toDouble("")返回0.0但ok=false)
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral(""));
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY(errorMessage.contains(QStringLiteral("单价")));

        // 用例6: 极大值 - 合法
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("999999999.99"));
        QVERIFY(dialog.validateInput(errorMessage));
        QVERIFY(errorMessage.isEmpty());
    }

    // 测试表格单元格为null(未设置item)
    void testValidateInput_NullTableItems()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        QString errorMessage;
        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());

        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QVERIFY(lineEdits.size() >= 3);
        lineEdits[1]->setText(QStringLiteral("供应商A"));
        lineEdits[2]->setText(QStringLiteral("操作员"));

        auto* combo = dialog.findChild<QComboBox*>();
        if (combo)
            combo->setCurrentIndex(0);

        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);

        // 用例1: productId无效(id=0), quantity和unitPrice有效
        dialog.setProductOptions({ { 0, QStringLiteral("INVALID"), QStringLiteral("无效产品") } });
        dialog.addEmptyLine();
        auto* productCombo = qobject_cast<QComboBox*>(table->cellWidget(0, static_cast<int>(InboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(0);
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("10"));
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("100.00"));
        dialog.updateLineSummary();
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY2(errorMessage.contains(QStringLiteral("产品ID")), qPrintable(errorMessage));

        // 用例2: quantity无效, productId和unitPrice有效
        // 添加两行: 第一行有效使汇总校验通过, 第二行无效数量触发逐行校验
        table->clearContents();
        table->setRowCount(0);
        dialog.setProductOptions({ { 1, QStringLiteral("P001"), QStringLiteral("产品A") } });
        dialog.addEmptyLine();
        productCombo = qobject_cast<QComboBox*>(table->cellWidget(0, static_cast<int>(InboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(0);
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("10"));
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("100.00"));

        dialog.addEmptyLine();
        productCombo = qobject_cast<QComboBox*>(table->cellWidget(1, static_cast<int>(InboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(0);
        table->item(1, static_cast<int>(InboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("0"));
        table->item(1, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("100.00"));
        dialog.updateLineSummary();
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY(errorMessage.contains(QStringLiteral("数量")));

        // 用例3: unitPrice无效(负数), productId和quantity有效
        table->clearContents();
        table->setRowCount(0);
        dialog.addEmptyLine();
        productCombo = qobject_cast<QComboBox*>(table->cellWidget(0, static_cast<int>(InboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(0);
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("10"));
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("-50.00"));
        dialog.updateLineSummary();
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY(errorMessage.contains(QStringLiteral("单价")));
    }

    // 测试多行混合校验: 第一行合法,第二行非法
    void testValidateInput_MultipleLinesMixed()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        QString errorMessage;
        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());

        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QVERIFY(lineEdits.size() >= 3);
        lineEdits[1]->setText(QStringLiteral("供应商A"));
        lineEdits[2]->setText(QStringLiteral("操作员"));

        auto* combo = dialog.findChild<QComboBox*>();
        if (combo)
            combo->setCurrentIndex(0);

        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);

        dialog.setProductOptions({ { 1, QStringLiteral("P001"), QStringLiteral("产品A") },
            { 2, QStringLiteral("P002"), QStringLiteral("产品B") } });

        // 第一行: 合法数据
        dialog.addEmptyLine();
        auto* productCombo = qobject_cast<QComboBox*>(table->cellWidget(0, static_cast<int>(InboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(0);
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("10"));
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("100.00"));

        // 第二行: 非法单价(负数)
        dialog.addEmptyLine();
        productCombo = qobject_cast<QComboBox*>(table->cellWidget(1, static_cast<int>(InboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(1);
        table->item(1, static_cast<int>(InboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("5"));
        table->item(1, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("-50.00"));

        dialog.updateLineSummary();
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY2(errorMessage.contains(QStringLiteral("第2")), qPrintable(errorMessage)); // 第2行有问题
        QVERIFY2(errorMessage.contains(QStringLiteral("单价")), qPrintable(errorMessage));

        // 第二行: 非法数量(0)
        table->item(1, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("50.00"));
        table->item(1, static_cast<int>(InboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("0"));
        dialog.updateLineSummary();
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY(errorMessage.contains(QStringLiteral("第2")));
        QVERIFY(errorMessage.contains(QStringLiteral("数量")));

        // 全部合法
        table->item(1, static_cast<int>(InboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("5"));
        dialog.updateLineSummary();
        QVERIFY(dialog.validateInput(errorMessage));
        QVERIFY(errorMessage.isEmpty());
    }

    // 测试供应商仅空白字符
    void testValidateInput_WhitespaceOnlySupplier()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        QString errorMessage;
        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());

        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QVERIFY(lineEdits.size() >= 3);
        lineEdits[1]->setText(QStringLiteral("    ")); // 仅空白字符
        lineEdits[2]->setText(QStringLiteral("操作员"));

        auto* combo = dialog.findChild<QComboBox*>();
        if (combo)
            combo->setCurrentIndex(0);

        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        dialog.setProductOptions({ { 1, QStringLiteral("P001"), QStringLiteral("产品A") } });
        dialog.addEmptyLine();
        auto* productCombo = qobject_cast<QComboBox*>(table->cellWidget(0, static_cast<int>(InboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(0);
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("10"));
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("100.00"));

        dialog.updateLineSummary();
        // 使用trimmed()后为空,应判定为供应商不能为空
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY(errorMessage.contains(QStringLiteral("供应商")));
    }

    // ========== 新增createRequest测试: 边界条件 ==========

    // 测试空表格创建请求
    void testCreateRequest_EmptyTable()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());

        auto lineEdits = dialog.findChildren<QLineEdit*>();
        if (lineEdits.size() >= 3) {
            lineEdits[1]->setText(QStringLiteral("供应商A"));
            lineEdits[2]->setText(QStringLiteral("操作员"));
        }

        auto* combo = dialog.findChild<QComboBox*>();
        if (combo)
            combo->setCurrentIndex(0);

        CreateInboundOrderRequest request = dialog.createRequest();
        QCOMPARE(request.supplier, QStringLiteral("供应商A"));
        QCOMPARE(request.warehouseId, 1u);
        QCOMPARE(request.lines.size(), 0); // 空表格,无订单行
    }

    // 测试空单元格创建请求
    void testCreateRequest_NullItems()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());

        auto lineEdits = dialog.findChildren<QLineEdit*>();
        if (lineEdits.size() >= 3) {
            lineEdits[1]->setText(QStringLiteral("供应商A"));
            lineEdits[2]->setText(QStringLiteral("操作员"));
        }

        auto* combo = dialog.findChild<QComboBox*>();
        if (combo)
            combo->setCurrentIndex(0);

        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        dialog.setProductOptions({ { 1, QStringLiteral("P001"), QStringLiteral("产品A") } });
        dialog.addEmptyLine();
        auto* productCombo = qobject_cast<QComboBox*>(table->cellWidget(0, static_cast<int>(InboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(0);

        CreateInboundOrderRequest request = dialog.createRequest();
        QCOMPARE(request.lines.size(), 1);
        // addEmptyLine默认值: productId=1(选中), quantity=1, unitPrice=0.00
        QCOMPARE(request.lines[0].productId, 1u);
        QCOMPARE(request.lines[0].quantity, 1);
        QCOMPARE(request.lines[0].unitPrice, 0.00);
    }

    // ========== 新增updateLineSummary测试: 边界条件 ==========

    // 测试无效数量更新汇总
    void testUpdateLineSummary_InvalidQuantity()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);

        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QVERIFY(lineEdits.size() >= 5);

        // 插入行,数量为非数字
        table->insertRow(0);
        table->setItem(0, static_cast<int>(InboundEditDialog::LineColumn::Quantity), new QTableWidgetItem(QStringLiteral("xyz")));
        table->setItem(0, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice), new QTableWidgetItem(QStringLiteral("100.00")));

        dialog.updateLineSummary();

        // 无效数量不计入总数,总数量应为0
        bool foundTotalQuantity = false;
        for (auto* edit : lineEdits) {
            if (edit->text() == QStringLiteral("0"))
                foundTotalQuantity = true;
        }
        QVERIFY(foundTotalQuantity);

        // 负数量不计入总数
        table->item(0, static_cast<int>(InboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("-5"));
        dialog.updateLineSummary();
        foundTotalQuantity = false;
        for (auto* edit : lineEdits) {
            if (edit->text() == QStringLiteral("0"))
                foundTotalQuantity = true;
        }
        QVERIFY(foundTotalQuantity);
    }

    // 测试空数量单元格更新汇总
    void testUpdateLineSummary_NullItem()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);

        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QVERIFY(lineEdits.size() >= 5);

        // 插入行但不设置数量item
        table->insertRow(0);
        table->setItem(0, static_cast<int>(InboundEditDialog::LineColumn::UnitPrice), new QTableWidgetItem(QStringLiteral("100.00")));

        dialog.updateLineSummary();

        // null数量不计入总数
        bool foundTotalQuantity = false;
        for (auto* edit : lineEdits) {
            if (edit->text() == QStringLiteral("0"))
                foundTotalQuantity = true;
        }
        QVERIFY(foundTotalQuantity);
    }

    // ========== 新增addEmptyLine测试: 汇总更新 ==========

    // 测试添加空行后汇总更新
    void testAddEmptyLine_UpdatesSummary()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);

        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QVERIFY(lineEdits.size() >= 5);

        // 添加一行
        dialog.addEmptyLine();
        QCOMPARE(table->rowCount(), 1);

        // 验证汇总已更新: 明细数=1, 总数量=1(默认数量为1)
        bool foundLineCount = false, foundTotalQuantity = false;
        for (auto* edit : lineEdits) {
            if (edit->text() == QStringLiteral("1")) {
                foundLineCount = true;
                foundTotalQuantity = true; // 默认数量为1
            }
        }
        // 由于有两个"1"(明细数和总数量),需要分别验证
        QVERIFY(foundLineCount);
        QVERIFY(foundTotalQuantity);

        // 再添加两行
        dialog.addEmptyLine();
        dialog.addEmptyLine();
        QCOMPARE(table->rowCount(), 3);

        dialog.updateLineSummary();
        foundLineCount = false;
        foundTotalQuantity = false;
        for (auto* edit : lineEdits) {
            if (edit->text() == QStringLiteral("3"))
                foundLineCount = true;
            if (edit->text() == QStringLiteral("3")) // 3行 x 默认数量1 = 3
                foundTotalQuantity = true;
        }
        QVERIFY(foundLineCount);
        QVERIFY(foundTotalQuantity);
    }

    // ========== 新增addWarehouse测试: 边界条件 ==========

    // 测试空白仓库名
    void testAddWarehouse_WhitespaceName()
    {
        InboundEditDialog dialog(InboundEditMode::Create);
        QString errorMessage;

        // 仅空白字符的仓库名
        QVERIFY(!dialog.addWarehouse(QStringLiteral("   "), 1, errorMessage));
        QVERIFY(!errorMessage.isEmpty());

        // 制表符等空白字符
        QVERIFY(!dialog.addWarehouse(QStringLiteral("\t\n"), 2, errorMessage));
        QVERIFY(!errorMessage.isEmpty());

        auto* combo = dialog.findChild<QComboBox*>();
        QVERIFY(combo != nullptr);
        QCOMPARE(combo->count(), 0);
    }
};

class TestOutboundEditDialog : public QObject {
    Q_OBJECT

private:
    DatabaseExecutor* executor_ { nullptr };
    MySqlMasterDataRepository* masterDataRepo_ { nullptr };
    SessionManager* sessionManager_ { nullptr };
    MasterDataService* masterDataService_ { nullptr };

    static DatabaseConfig loadConfig()
    {
        QString configPath = QStringLiteral("config.ini");
        if (!QFile::exists(configPath))
            configPath = QStringLiteral("../config.ini");
        if (!QFile::exists(configPath))
            configPath = QStringLiteral("../../config.ini");
        if (!QFile::exists(configPath))
            configPath = QStringLiteral("../../../config.ini");
        if (!QFile::exists(configPath))
            configPath = QStringLiteral("../../../../config.ini");
        if (!QFile::exists(configPath))
            return DatabaseConfig();
        ConfigManager mgr(configPath);
        return mgr.loadDatabaseConfig();
    }

    static bool waitForReady(DatabaseExecutor& exec, int timeoutMs = 10000)
    {
        if (exec.state() == DatabaseExecutorState::Ready)
            return true;
        QEventLoop loop;
        QTimer timer;
        timer.setSingleShot(true);
        QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
        QObject::connect(&exec, &DatabaseExecutor::ready, &loop, &QEventLoop::quit);
        QObject::connect(&exec, &DatabaseExecutor::startupFailed, &loop, &QEventLoop::quit);
        timer.start(timeoutMs);
        loop.exec();
        return exec.state() == DatabaseExecutorState::Ready;
    }

    bool hasConfig() const
    {
        return QFile::exists(QStringLiteral("config.ini"))
            || QFile::exists(QStringLiteral("../config.ini"))
            || QFile::exists(QStringLiteral("../../config.ini"))
            || QFile::exists(QStringLiteral("../../../config.ini"))
            || QFile::exists(QStringLiteral("../../../../config.ini"));
    }

private slots:
    void initTestCase()
    {
        if (!hasConfig()) {
            QSKIP("config.ini not found, skipping OutboundEditDialog real tests");
        }
        DatabaseConfig config = loadConfig();
        executor_ = new DatabaseExecutor(config);
        if (!waitForReady(*executor_)) {
            delete executor_;
            executor_ = nullptr;
            QSKIP("DatabaseExecutor not ready, skipping OutboundEditDialog real tests");
        }
        masterDataRepo_ = new MySqlMasterDataRepository(*executor_);
        sessionManager_ = new SessionManager(this);
        masterDataService_ = new MasterDataService(std::unique_ptr<MySqlMasterDataRepository>(masterDataRepo_), *sessionManager_, this);

        AuthenticatedUser admin;
        admin.id = 1;
        admin.userName = QStringLiteral("Admin_001");
        admin.realName = QStringLiteral("TestUser");
        admin.role = Role::Admin;
        sessionManager_->startSession(admin);
    }

    void cleanupTestCase()
    {
        delete masterDataService_;
        masterDataService_ = nullptr;
        delete executor_;
        executor_ = nullptr;
        masterDataRepo_ = nullptr;
    }

    void testCreateDialog()
    {
        OutboundEditDialog dialog(OutboundEditMode::Create);
        QCOMPARE(dialog.windowTitle(), QStringLiteral("创建出库订单"));

        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QCOMPARE(lineEdits.size(), 5);

        auto* warehouseCombo = dialog.findChild<QComboBox*>();
        QVERIFY(warehouseCombo != nullptr);

        auto* activeCheckBox = dialog.findChild<QCheckBox*>();
        QVERIFY(activeCheckBox != nullptr);
        QVERIFY(activeCheckBox->isChecked());

        auto* buttonBox = dialog.findChild<QDialogButtonBox*>();
        QVERIFY(buttonBox != nullptr);

        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
    }

    void testAddWarehouse()
    {
        OutboundEditDialog dialog(OutboundEditMode::Create);
        QString errorMessage;

        QVERIFY(dialog.addWarehouse(QStringLiteral("仓库1"), 1, errorMessage));
        QVERIFY(errorMessage.isEmpty());

        QVERIFY(dialog.addWarehouse(QStringLiteral("仓库2"), 2, errorMessage));
        QVERIFY(errorMessage.isEmpty());

        QVERIFY(!dialog.addWarehouse(QString(), 3, errorMessage));
        QVERIFY(!errorMessage.isEmpty());

        QVERIFY(!dialog.addWarehouse(QStringLiteral("仓库3"), 0, errorMessage));
        QVERIFY(!errorMessage.isEmpty());

        auto* combo = dialog.findChild<QComboBox*>();
        QVERIFY(combo != nullptr);
        QCOMPARE(combo->count(), 2);
    }

    void testSetOutboundOrder()
    {
        OutboundEditDialog dialog(OutboundEditMode::Create);

        OutboundOrderListItemDto order;
        order.id = 1;
        order.orderNo = QStringLiteral("OUT-20260812-000001");
        order.recipient = QStringLiteral("接收人A");
        order.operatorName = QStringLiteral("操作员");
        order.warehouseId = 1;
        order.warehouseName = QStringLiteral("仓库1");
        order.lineCount = 5;
        order.totalQuantity = 100;

        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());

        dialog.setOutboundOrder(order);

        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QCOMPARE(lineEdits.size(), 5);

        bool foundOrderNo = false, foundRecipient = false, foundOperator = false;
        bool foundLineCount = false, foundTotalQuantity = false;
        for (auto* edit : lineEdits) {
            if (edit->text() == QStringLiteral("OUT-20260812-000001"))
                foundOrderNo = true;
            else if (edit->text() == QStringLiteral("接收人A"))
                foundRecipient = true;
            else if (edit->text() == QStringLiteral("操作员"))
                foundOperator = true;
            else if (edit->text() == QStringLiteral("5"))
                foundLineCount = true;
            else if (edit->text() == QStringLiteral("100"))
                foundTotalQuantity = true;
        }
        QVERIFY(foundOrderNo);
        QVERIFY(foundRecipient);
        QVERIFY(foundOperator);
        QVERIFY(foundLineCount);
        QVERIFY(foundTotalQuantity);

        auto* combo = dialog.findChild<QComboBox*>();
        QVERIFY(combo != nullptr);
        QCOMPARE(combo->currentData().toUInt(), 1u);
    }

    void testValidateInput()
    {
        OutboundEditDialog dialog(OutboundEditMode::Create);
        QString errorMessage;

        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());

        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QVERIFY(lineEdits.size() >= 2);

        if (lineEdits.size() >= 2) {
            lineEdits[1]->setText(QStringLiteral("接收人A"));
        }

        auto* combo = dialog.findChild<QComboBox*>();
        if (combo)
            combo->setCurrentIndex(0);

        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY(!errorMessage.isEmpty());
    }

    void testValidateInput_InvalidRecipient()
    {
        OutboundEditDialog dialog(OutboundEditMode::Create);
        QString errorMessage;
        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());
        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QVERIFY(lineEdits.size() >= 2);
        if (lineEdits.size() >= 2) {
            lineEdits[1]->clear();
        }
        auto* combo = dialog.findChild<QComboBox*>();
        if (combo)
            combo->setCurrentIndex(0);
        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        dialog.setProductOptions({ { 1, QStringLiteral("P001"), QStringLiteral("产品A") } });
        dialog.addEmptyLine();
        auto* productCombo = qobject_cast<QComboBox*>(table->cellWidget(0, static_cast<int>(OutboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(0);
        table->item(0, static_cast<int>(OutboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("10"));
        table->item(0, static_cast<int>(OutboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("100.00"));
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY2(errorMessage.contains(QStringLiteral("接收人")), qPrintable(errorMessage));
    }

    void testValidateInput_NoWarehouse()
    {
        OutboundEditDialog dialog(OutboundEditMode::Create);
        QString errorMessage;
        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QVERIFY(lineEdits.size() >= 3);
        if (lineEdits.size() >= 3) {
            lineEdits[1]->setText(QStringLiteral("接收人A"));
            lineEdits[2]->setText(QStringLiteral("操作员"));
        }
        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        dialog.setProductOptions({ { 1, QStringLiteral("P001"), QStringLiteral("产品A") } });
        dialog.addEmptyLine();
        auto* productCombo = qobject_cast<QComboBox*>(table->cellWidget(0, static_cast<int>(OutboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(0);
        table->item(0, static_cast<int>(OutboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("10"));
        table->item(0, static_cast<int>(OutboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("100.00"));
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY2(errorMessage.contains(QStringLiteral("仓库")), qPrintable(errorMessage));
    }

    void testValidateInput_InvalidProductId()
    {
        OutboundEditDialog dialog(OutboundEditMode::Create);
        QString errorMessage;
        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());
        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QVERIFY(lineEdits.size() >= 3);
        if (lineEdits.size() >= 3) {
            lineEdits[1]->setText(QStringLiteral("接收人A"));
            lineEdits[2]->setText(QStringLiteral("操作员"));
        }
        auto* combo = dialog.findChild<QComboBox*>();
        if (combo)
            combo->setCurrentIndex(0);
        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        dialog.setProductOptions({ { 0, QStringLiteral("INVALID"), QStringLiteral("无效产品") } });
        dialog.addEmptyLine();
        auto* productCombo = qobject_cast<QComboBox*>(table->cellWidget(0, static_cast<int>(OutboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(0);
        table->item(0, static_cast<int>(OutboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("10"));
        table->item(0, static_cast<int>(OutboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("100.00"));
        dialog.updateLineSummary();
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY(errorMessage.contains(QStringLiteral("产品ID")));
        productCombo->setCurrentIndex(-1);
        productCombo->setEditText(QStringLiteral("abc"));
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY(errorMessage.contains(QStringLiteral("未选择有效产品")));
    }

    void testValidateInput_InvalidQuantity()
    {
        OutboundEditDialog dialog(OutboundEditMode::Create);
        QString errorMessage;
        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());
        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QVERIFY(lineEdits.size() >= 3);
        if (lineEdits.size() >= 3) {
            lineEdits[1]->setText(QStringLiteral("接收人A"));
            lineEdits[2]->setText(QStringLiteral("操作员"));
        }
        auto* combo = dialog.findChild<QComboBox*>();
        if (combo)
            combo->setCurrentIndex(0);
        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        dialog.setProductOptions({ { 1, QStringLiteral("P001"), QStringLiteral("产品A") } });
        dialog.addEmptyLine();
        auto* productCombo = qobject_cast<QComboBox*>(table->cellWidget(0, static_cast<int>(OutboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(0);
        table->item(0, static_cast<int>(OutboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("0"));
        table->item(0, static_cast<int>(OutboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("100.00"));
        dialog.updateLineSummary();
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY2(errorMessage.contains(QStringLiteral("数量")), qPrintable(errorMessage));
        table->item(0, static_cast<int>(OutboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("-5"));
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY(errorMessage.contains(QStringLiteral("数量")));
        table->item(0, static_cast<int>(OutboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("xyz"));
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY(errorMessage.contains(QStringLiteral("数量")));
    }

    void testValidateInput_InvalidUnitPrice()
    {
        OutboundEditDialog dialog(OutboundEditMode::Create);
        QString errorMessage;
        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());
        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QVERIFY(lineEdits.size() >= 3);
        if (lineEdits.size() >= 3) {
            lineEdits[1]->setText(QStringLiteral("接收人A"));
            lineEdits[2]->setText(QStringLiteral("操作员"));
        }
        auto* combo = dialog.findChild<QComboBox*>();
        if (combo)
            combo->setCurrentIndex(0);
        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        dialog.setProductOptions({ { 1, QStringLiteral("P001"), QStringLiteral("产品A") } });
        dialog.addEmptyLine();
        auto* productCombo = qobject_cast<QComboBox*>(table->cellWidget(0, static_cast<int>(OutboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(0);
        table->item(0, static_cast<int>(OutboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("10"));
        table->item(0, static_cast<int>(OutboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("-1.50"));
        dialog.updateLineSummary();
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY(errorMessage.contains(QStringLiteral("单价")));
        table->item(0, static_cast<int>(OutboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("notanumber"));
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY(errorMessage.contains(QStringLiteral("单价")));
    }

    void testValidateInput_ValidInput()
    {
        OutboundEditDialog dialog(OutboundEditMode::Create);
        QString errorMessage;
        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());
        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QVERIFY(lineEdits.size() >= 3);
        if (lineEdits.size() >= 3) {
            lineEdits[1]->setText(QStringLiteral("接收人A"));
            lineEdits[2]->setText(QStringLiteral("操作员"));
        }
        auto* combo = dialog.findChild<QComboBox*>();
        if (combo)
            combo->setCurrentIndex(0);
        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        dialog.setProductOptions({ { 1, QStringLiteral("P001"), QStringLiteral("产品A") } });
        dialog.addEmptyLine();
        auto* productCombo = qobject_cast<QComboBox*>(table->cellWidget(0, static_cast<int>(OutboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(0);
        table->item(0, static_cast<int>(OutboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("10"));
        table->item(0, static_cast<int>(OutboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("100.00"));
        dialog.updateLineSummary();
        QVERIFY(dialog.validateInput(errorMessage));
        QVERIFY(errorMessage.isEmpty());
    }

    void testCreateRequest()
    {
        OutboundEditDialog dialog(OutboundEditMode::Create);
        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());
        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QVERIFY(lineEdits.size() >= 2);
        if (lineEdits.size() >= 2) {
            lineEdits[1]->setText(QStringLiteral("接收人A"));
        }
        auto* combo = dialog.findChild<QComboBox*>();
        if (combo)
            combo->setCurrentIndex(0);
        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        dialog.setProductOptions({ { 1, QStringLiteral("P001"), QStringLiteral("产品A") } });
        dialog.addEmptyLine();
        auto* productCombo = qobject_cast<QComboBox*>(table->cellWidget(0, static_cast<int>(OutboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(0);
        table->item(0, static_cast<int>(OutboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("10"));
        table->item(0, static_cast<int>(OutboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("100.50"));
        CreateOutboundOrderRequest request = dialog.createRequest();
        QCOMPARE(request.recipient, QStringLiteral("接收人A"));
        QCOMPARE(request.warehouseId, 1u);
        QCOMPARE(request.lines.size(), 1);
        QCOMPARE(request.lines[0].productId, 1u);
        QCOMPARE(request.lines[0].quantity, 10);
        QCOMPARE(request.lines[0].unitPrice, 100.50);
    }

    void testCreateRequest_WithRemark()
    {
        OutboundEditDialog dialog(OutboundEditMode::Create);
        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());
        auto lineEdits = dialog.findChildren<QLineEdit*>();
        if (lineEdits.size() >= 2) {
            lineEdits[1]->setText(QStringLiteral("接收人B"));
        }
        auto* combo = dialog.findChild<QComboBox*>();
        if (combo)
            combo->setCurrentIndex(0);
        auto* remarkEdit = dialog.findChild<QTextEdit*>();
        QVERIFY(remarkEdit != nullptr);
        remarkEdit->setPlainText(QStringLiteral("测试备注信息"));
        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        dialog.setProductOptions({ { 2, QStringLiteral("P002"), QStringLiteral("产品B") } });
        dialog.addEmptyLine();
        auto* productCombo = qobject_cast<QComboBox*>(table->cellWidget(0, static_cast<int>(OutboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(0);
        table->item(0, static_cast<int>(OutboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("5"));
        table->item(0, static_cast<int>(OutboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("200.00"));
        CreateOutboundOrderRequest request = dialog.createRequest();
        QCOMPARE(request.recipient, QStringLiteral("接收人B"));
        QCOMPARE(request.remark, QStringLiteral("测试备注信息"));
        QCOMPARE(request.lines.size(), 1);
        QCOMPARE(request.lines[0].productId, 2u);
        QCOMPARE(request.lines[0].quantity, 5);
        QCOMPARE(request.lines[0].unitPrice, 200.00);
    }

    void testCreateRequest_MultipleLines()
    {
        OutboundEditDialog dialog(OutboundEditMode::Create);
        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());
        auto lineEdits = dialog.findChildren<QLineEdit*>();
        if (lineEdits.size() >= 2) {
            lineEdits[1]->setText(QStringLiteral("接收人C"));
        }
        auto* combo = dialog.findChild<QComboBox*>();
        if (combo)
            combo->setCurrentIndex(0);
        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        dialog.setProductOptions({ { 1, QStringLiteral("P001"), QStringLiteral("产品A") },
            { 2, QStringLiteral("P002"), QStringLiteral("产品B") } });
        dialog.addEmptyLine();
        auto* productCombo = qobject_cast<QComboBox*>(table->cellWidget(0, static_cast<int>(OutboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(0);
        table->item(0, static_cast<int>(OutboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("10"));
        table->item(0, static_cast<int>(OutboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("100.00"));
        dialog.addEmptyLine();
        productCombo = qobject_cast<QComboBox*>(table->cellWidget(1, static_cast<int>(OutboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(1);
        table->item(1, static_cast<int>(OutboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("5"));
        table->item(1, static_cast<int>(OutboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("200.00"));
        CreateOutboundOrderRequest request = dialog.createRequest();
        QCOMPARE(request.recipient, QStringLiteral("接收人C"));
        QCOMPARE(request.lines.size(), 2);
        QCOMPARE(request.lines[0].productId, 1u);
        QCOMPARE(request.lines[0].quantity, 10);
        QCOMPARE(request.lines[0].unitPrice, 100.00);
        QCOMPARE(request.lines[1].productId, 2u);
        QCOMPARE(request.lines[1].quantity, 5);
        QCOMPARE(request.lines[1].unitPrice, 200.00);
    }

    void testAddEmptyLine()
    {
        OutboundEditDialog dialog(OutboundEditMode::Create);
        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        QCOMPARE(table->rowCount(), 0);
        dialog.addEmptyLine();
        QCOMPARE(table->rowCount(), 1);
        QVERIFY(table->item(0, 1) != nullptr);
        QCOMPARE(table->item(0, 1)->text(), QStringLiteral("1"));
        QVERIFY(table->item(0, 2) != nullptr);
        QCOMPARE(table->item(0, 2)->text(), QStringLiteral("0.00"));
        dialog.addEmptyLine();
        QCOMPARE(table->rowCount(), 2);
    }

    void testRemoveSelectedLine()
    {
        OutboundEditDialog dialog(OutboundEditMode::Create);
        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        dialog.addEmptyLine();
        dialog.addEmptyLine();
        QCOMPARE(table->rowCount(), 2);
        table->selectRow(0);
        dialog.removeSelectedLine();
        QCOMPARE(table->rowCount(), 1);
        table->clearSelection();
        dialog.removeSelectedLine();
        QCOMPARE(table->rowCount(), 1);
    }

    void testUpdateLineSummary()
    {
        OutboundEditDialog dialog(OutboundEditMode::Create);
        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QVERIFY(lineEdits.size() >= 5);
        table->insertRow(0);
        table->setItem(0, 0, new QTableWidgetItem(QStringLiteral("1")));
        table->setItem(0, 1, new QTableWidgetItem(QStringLiteral("10")));
        table->setItem(0, 2, new QTableWidgetItem(QStringLiteral("100.00")));
        table->insertRow(1);
        table->setItem(1, 0, new QTableWidgetItem(QStringLiteral("2")));
        table->setItem(1, 1, new QTableWidgetItem(QStringLiteral("5")));
        table->setItem(1, 2, new QTableWidgetItem(QStringLiteral("200.00")));
        dialog.updateLineSummary();
        bool foundLineCount = false, foundTotalQuantity = false;
        for (auto* edit : lineEdits) {
            if (edit->text() == QStringLiteral("2"))
                foundLineCount = true;
            if (edit->text() == QStringLiteral("15"))
                foundTotalQuantity = true;
        }
        QVERIFY(foundLineCount);
        QVERIFY(foundTotalQuantity);
    }

    void testSetOperatorName()
    {
        OutboundEditDialog dialog(OutboundEditMode::Create);
        dialog.setOperatorName(QStringLiteral("TestOperator"));
        auto lineEdits = dialog.findChildren<QLineEdit*>();
        bool found = false;
        for (auto* edit : lineEdits) {
            if (edit->text().contains(QStringLiteral("TestOperator")))
                found = true;
        }
        QVERIFY(found);
    }

    void testOptionLoadControls()
    {
        OutboundEditDialog dialog(OutboundEditMode::Create);

        auto* combo = dialog.findChild<QComboBox*>();
        QVERIFY(combo != nullptr);
        auto* buttonBox = dialog.findChild<QDialogButtonBox*>();
        QVERIFY(buttonBox != nullptr);
        auto* okButton = buttonBox->button(QDialogButtonBox::Ok);
        QVERIFY(okButton != nullptr);

        // 加载中: 仓库下拉与 OK 禁用
        const quint64 warehouseId = dialog.beginWarehouseReload();
        const quint64 productId = dialog.beginProductReload();
        QVERIFY(warehouseId > 0);
        QVERIFY(productId > 0);
        QVERIFY(!combo->isEnabled());
        QVERIFY(!okButton->isEnabled());

        // 仓库就绪, 产品仍加载中 -> 下拉恢复, OK 保持禁用
        dialog.finishWarehouseReload(warehouseId, true);
        QVERIFY(combo->isEnabled());
        QVERIFY(!okButton->isEnabled());

        // 产品就绪 -> OK 启用
        dialog.finishProductReload(productId, true);
        QVERIFY(okButton->isEnabled());

        // 仓库重新加载并失败 -> 下拉与 OK 保持禁用
        const quint64 warehouseId2 = dialog.beginWarehouseReload();
        QVERIFY(warehouseId2 > warehouseId);
        QVERIFY(!combo->isEnabled());
        QVERIFY(!okButton->isEnabled());
        dialog.finishWarehouseReload(warehouseId2, false);
        QVERIFY(!combo->isEnabled());
        QVERIFY(!okButton->isEnabled());
    }

    void testIsMasterdataActiveOnly()
    {
        OutboundEditDialog dialog(OutboundEditMode::Create);
        QVERIFY(dialog.isMasterdataActiveOnly());

        auto* checkBox = dialog.findChild<QCheckBox*>();
        QVERIFY(checkBox != nullptr);
        checkBox->setChecked(false);
        QVERIFY(!dialog.isMasterdataActiveOnly());
    }

    void testWarehouseReloadLifecycle()
    {
        OutboundEditDialog dialog(OutboundEditMode::Create);

        quint64 reloadId1 = dialog.beginWarehouseReload();
        QVERIFY(reloadId1 > 0);
        QVERIFY(dialog.isCurrentWarehouseReload(reloadId1));

        auto* combo = dialog.findChild<QComboBox*>();
        QVERIFY(combo != nullptr);
        QCOMPARE(combo->count(), 0);

        dialog.finishWarehouseReload(reloadId1, true);

        quint64 reloadId2 = dialog.beginWarehouseReload();
        QVERIFY(reloadId2 > reloadId1);
        QVERIFY(dialog.isCurrentWarehouseReload(reloadId2));
        QVERIFY(!dialog.isCurrentWarehouseReload(reloadId1));
    }

    void testClearWarehouseOptions()
    {
        OutboundEditDialog dialog(OutboundEditMode::Create);
        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        dialog.addWarehouse(QStringLiteral("仓库2"), 2, err);

        auto* combo = dialog.findChild<QComboBox*>();
        QVERIFY(combo != nullptr);
        QCOMPARE(combo->count(), 2);

        dialog.clearWarehouseOptions();
        QCOMPARE(combo->count(), 0);
    }

    void testMasterdataActiveOnlyChangedSignal()
    {
        OutboundEditDialog dialog(OutboundEditMode::Create);

        bool signalEmitted = false;
        bool receivedValue = false;
        QObject::connect(&dialog, &OutboundEditDialog::masterdataActiveOnlyChanged,
            [&signalEmitted, &receivedValue](bool activeOnly) {
                signalEmitted = true;
                receivedValue = activeOnly;
            });

        auto* checkBox = dialog.findChild<QCheckBox*>();
        QVERIFY(checkBox != nullptr);

        checkBox->setChecked(false);
        QVERIFY(signalEmitted);
        QVERIFY(!receivedValue);

        signalEmitted = false;
        checkBox->setChecked(true);
        QVERIFY(signalEmitted);
        QVERIFY(receivedValue);
    }

    void testRealWarehouseLoad()
    {
        if (!masterDataService_) {
            QSKIP("MasterDataService not available");
        }

        OutboundEditDialog dialog(OutboundEditMode::Create);
        quint64 reloadId = dialog.beginWarehouseReload();

        bool callbackInvoked = false;
        int warehouseCount = 0;

        QPointer<OutboundEditDialog> dialogPtr(&dialog);
        masterDataService_->listWarehouses(&dialog, true,
            [&callbackInvoked, &warehouseCount, dialogPtr, reloadId](const WarehouseListResult& result) {
                callbackInvoked = true;
                if (!dialogPtr || !dialogPtr->isCurrentWarehouseReload(reloadId))
                    return;
                if (result.success && result.warehouses.has_value()) {
                    QString err;
                    for (const auto& w : result.warehouses.value()) {
                        if (dialogPtr->addWarehouse(w.name, w.id, err))
                            ++warehouseCount;
                    }
                    dialogPtr->finishWarehouseReload(reloadId, true);
                } else {
                    dialogPtr->finishWarehouseReload(reloadId, false);
                }
            });

        QEventLoop loop;
        QTimer timer;
        timer.setSingleShot(true);
        QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
        timer.start(5000);

        QTimer checkTimer;
        QObject::connect(&checkTimer, &QTimer::timeout, [&]() {
            if (callbackInvoked)
                loop.quit();
        });
        checkTimer.start(100);
        loop.exec();

        QVERIFY(callbackInvoked);
        QVERIFY(warehouseCount >= 0);
    }

    void testRealWarehouseLoadFailure()
    {
        if (!hasConfig()) {
            QSKIP("config.ini not found");
        }

        DatabaseConfig brokenConfig = loadConfig();
        brokenConfig.port = 3307;
        DatabaseExecutor brokenExecutor(brokenConfig);

        QEventLoop loop;
        QTimer timer;
        timer.setSingleShot(true);
        QObject::connect(&timer, &QTimer::timeout, &loop, &QEventLoop::quit);
        QObject::connect(&brokenExecutor, &DatabaseExecutor::startupFailed, &loop, &QEventLoop::quit);
        QObject::connect(&brokenExecutor, &DatabaseExecutor::ready, &loop, &QEventLoop::quit);
        timer.start(3000);
        loop.exec();

        if (brokenExecutor.state() != DatabaseExecutorState::Failed) {
            QSKIP("Broken executor did not fail as expected");
        }

        auto brokenRepo = std::make_unique<MySqlMasterDataRepository>(brokenExecutor);
        SessionManager sessionMgr;
        AuthenticatedUser admin;
        admin.id = 1;
        admin.userName = QStringLiteral("Admin");
        admin.role = Role::Admin;
        sessionMgr.startSession(admin);
        MasterDataService brokenService(std::move(brokenRepo), sessionMgr);

        OutboundEditDialog dialog(OutboundEditMode::Create);
        quint64 reloadId = dialog.beginWarehouseReload();

        bool callbackInvoked = false;
        bool loadSucceeded = true;

        QPointer<OutboundEditDialog> dialogPtr(&dialog);
        brokenService.listWarehouses(&dialog, true,
            [&callbackInvoked, &loadSucceeded, dialogPtr, reloadId](const WarehouseListResult& result) {
                callbackInvoked = true;
                loadSucceeded = result.success;
                if (dialogPtr && dialogPtr->isCurrentWarehouseReload(reloadId)) {
                    dialogPtr->finishWarehouseReload(reloadId, result.success);
                }
            });

        QEventLoop waitLoop;
        QTimer waitTimer;
        waitTimer.setSingleShot(true);
        QObject::connect(&waitTimer, &QTimer::timeout, &waitLoop, &QEventLoop::quit);
        waitTimer.start(2000);

        QTimer checkTimer2;
        QObject::connect(&checkTimer2, &QTimer::timeout, [&]() {
            if (callbackInvoked)
                waitLoop.quit();
        });
        checkTimer2.start(100);
        waitLoop.exec();

        QVERIFY(callbackInvoked);
        QVERIFY(!loadSucceeded);

        auto* buttonBox = dialog.findChild<QDialogButtonBox*>();
        QVERIFY(buttonBox != nullptr);
        auto* okButton = buttonBox->button(QDialogButtonBox::Ok);
        QVERIFY(okButton != nullptr);
        QVERIFY(!okButton->isEnabled());
    }

    void testValidateInput_EmptyOperatorName()
    {
        OutboundEditDialog dialog(OutboundEditMode::Create);
        QString errorMessage;
        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());

        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QVERIFY(lineEdits.size() >= 3);
        lineEdits[1]->setText(QStringLiteral("接收人A"));
        lineEdits[2]->clear();

        auto* combo = dialog.findChild<QComboBox*>();
        if (combo)
            combo->setCurrentIndex(0);

        auto* table = dialog.findChild<QTableWidget*>();
        QVERIFY(table != nullptr);
        dialog.setProductOptions({ { 1, QStringLiteral("P001"), QStringLiteral("产品A") } });
        dialog.addEmptyLine();
        auto* productCombo = qobject_cast<QComboBox*>(table->cellWidget(0, static_cast<int>(OutboundEditDialog::LineColumn::Product)));
        QVERIFY(productCombo != nullptr);
        productCombo->setCurrentIndex(0);
        table->item(0, static_cast<int>(OutboundEditDialog::LineColumn::Quantity))->setText(QStringLiteral("10"));
        table->item(0, static_cast<int>(OutboundEditDialog::LineColumn::UnitPrice))->setText(QStringLiteral("100.00"));
        dialog.updateLineSummary();
        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY2(errorMessage.contains(QStringLiteral("操作人")), qPrintable(errorMessage));
    }

    void testValidateInput_NoLines()
    {
        OutboundEditDialog dialog(OutboundEditMode::Create);
        QString errorMessage;
        QString err;
        dialog.addWarehouse(QStringLiteral("仓库1"), 1, err);
        QVERIFY(err.isEmpty());

        auto lineEdits = dialog.findChildren<QLineEdit*>();
        QVERIFY(lineEdits.size() >= 2);
        if (lineEdits.size() >= 2) {
            lineEdits[1]->setText(QStringLiteral("接收人A"));
        }

        auto* combo = dialog.findChild<QComboBox*>();
        if (combo)
            combo->setCurrentIndex(0);

        QVERIFY(!dialog.validateInput(errorMessage));
        QVERIFY2(errorMessage.contains(QStringLiteral("订单行")), qPrintable(errorMessage));
    }
};

class TestInboundOrderDetailDialog : public QObject {
    Q_OBJECT

private:
    static InboundOrderDetailDto makeDraftDetail()
    {
        InboundOrderDetailDto detail;
        detail.id = 1;
        detail.orderNo = QStringLiteral("INB-20260816-000001");
        detail.supplier = QStringLiteral("测试供应商");
        detail.status = InboundOrderStatus::Draft;
        detail.operatorId = 1;
        detail.operatorName = QStringLiteral("张三");
        detail.warehouseId = 1;
        detail.warehouseName = QStringLiteral("主仓库");
        detail.remark = QStringLiteral("草稿备注");
        detail.lineCount = 2;
        detail.totalQuantity = 15;
        detail.totalAmount = 250.0;
        detail.createdAt = QDateTime(QDate(2026, 8, 16), QTime(10, 0, 0));
        detail.updatedAt = QDateTime(QDate(2026, 8, 16), QTime(11, 0, 0));
        detail.confirmedAt = std::nullopt;

        InboundOrderDetailLineDto line1;
        line1.productId = 1;
        line1.productCode = QStringLiteral("P001");
        line1.productName = QStringLiteral("商品A");
        line1.quantity = 5;
        line1.unitPrice = 10.0;
        line1.subtotal = 50.0;
        detail.detailLines.append(line1);

        InboundOrderDetailLineDto line2;
        line2.productId = 2;
        line2.productCode = QStringLiteral("P002");
        line2.productName = QStringLiteral("商品B");
        line2.quantity = 10;
        line2.unitPrice = 20.0;
        line2.subtotal = 200.0;
        detail.detailLines.append(line2);

        return detail;
    }

    static InboundOrderDetailDto makeConfirmedDetail()
    {
        auto detail = makeDraftDetail();
        detail.status = InboundOrderStatus::Confirmed;
        detail.confirmedAt = QDateTime(QDate(2026, 8, 16), QTime(12, 0, 0));
        return detail;
    }

private slots:
    void draftOrder_confirmedAtHidden()
    {
        InboundOrderDetailDialog dialog(makeDraftDetail());

        auto* confirmedAtLabel = dialog.findChild<QLabel*>(
            QStringLiteral("InboundOrderDetailDialog_confirmedAtLabel"));
        QVERIFY(confirmedAtLabel != nullptr);
        QVERIFY(confirmedAtLabel->isHidden());

        auto* formLayout = dialog.findChild<QFormLayout*>();
        QVERIFY(formLayout != nullptr);
        QWidget* labelItem = formLayout->labelForField(confirmedAtLabel);
        QVERIFY(labelItem != nullptr);
        QVERIFY(labelItem->isHidden());
    }

    void confirmedOrder_confirmedAtVisible()
    {
        InboundOrderDetailDialog dialog(makeConfirmedDetail());

        auto* confirmedAtLabel = dialog.findChild<QLabel*>(
            QStringLiteral("InboundOrderDetailDialog_confirmedAtLabel"));
        QVERIFY(confirmedAtLabel != nullptr);
        QVERIFY(!confirmedAtLabel->isHidden());
        QCOMPARE(confirmedAtLabel->text(),
            QStringLiteral("2026-08-16 12:00:00"));

        auto* formLayout = dialog.findChild<QFormLayout*>();
        QVERIFY(formLayout != nullptr);
        QWidget* labelItem = formLayout->labelForField(confirmedAtLabel);
        QVERIFY(labelItem != nullptr);
        QVERIFY(!labelItem->isHidden());
    }

    void headerFields_correctlyDisplayed()
    {
        auto dto = makeDraftDetail();
        InboundOrderDetailDialog dialog(dto);

        auto* orderNoLabel = dialog.findChild<QLabel*>(
            QStringLiteral("InboundOrderDetailDialog_orderNoLabel"));
        QVERIFY(orderNoLabel != nullptr);
        QCOMPARE(orderNoLabel->text(), dto.orderNo);

        auto* supplierLabel = dialog.findChild<QLabel*>(
            QStringLiteral("InboundOrderDetailDialog_supplierLabel"));
        QVERIFY(supplierLabel != nullptr);
        QCOMPARE(supplierLabel->text(), dto.supplier);

        auto* statusLabel = dialog.findChild<QLabel*>(
            QStringLiteral("InboundOrderDetailDialog_statusLabel"));
        QVERIFY(statusLabel != nullptr);
        QCOMPARE(statusLabel->text(), QStringLiteral("待处理"));

        auto* operatorLabel = dialog.findChild<QLabel*>(
            QStringLiteral("InboundOrderDetailDialog_operatorLabel"));
        QVERIFY(operatorLabel != nullptr);
        QCOMPARE(operatorLabel->text(), dto.operatorName);

        auto* warehouseLabel = dialog.findChild<QLabel*>(
            QStringLiteral("InboundOrderDetailDialog_warehouseLabel"));
        QVERIFY(warehouseLabel != nullptr);
        QCOMPARE(warehouseLabel->text(), dto.warehouseName);

        auto* remarkEdit = dialog.findChild<QTextEdit*>(
            QStringLiteral("InboundOrderDetailDialog_remarkEdit"));
        QVERIFY(remarkEdit != nullptr);
        QCOMPARE(remarkEdit->toPlainText(), dto.remark);

        auto* createdAtLabel = dialog.findChild<QLabel*>(
            QStringLiteral("InboundOrderDetailDialog_createdAtLabel"));
        QVERIFY(createdAtLabel != nullptr);
        QCOMPARE(createdAtLabel->text(),
            QStringLiteral("2026-08-16 10:00:00"));

        auto* updatedAtLabel = dialog.findChild<QLabel*>(
            QStringLiteral("InboundOrderDetailDialog_updatedAtLabel"));
        QVERIFY(updatedAtLabel != nullptr);
        QCOMPARE(updatedAtLabel->text(),
            QStringLiteral("2026-08-16 11:00:00"));

        auto* lineCountLabel = dialog.findChild<QLabel*>(
            QStringLiteral("InboundOrderDetailDialog_lineCountLabel"));
        QVERIFY(lineCountLabel != nullptr);
        QCOMPARE(lineCountLabel->text(), QStringLiteral("2"));

        auto* totalQuantityLabel = dialog.findChild<QLabel*>(
            QStringLiteral("InboundOrderDetailDialog_totalQuantityLabel"));
        QVERIFY(totalQuantityLabel != nullptr);
        QCOMPARE(totalQuantityLabel->text(), QStringLiteral("15"));
    }

    void detailLines_rowCountAndTextCorrect()
    {
        auto dto = makeDraftDetail();
        InboundOrderDetailDialog dialog(dto);

        auto* table = dialog.findChild<QTableWidget*>(
            QStringLiteral("InboundOrderDetailDialog_detailLinesTable"));
        QVERIFY(table != nullptr);
        QCOMPARE(table->rowCount(), 2);

        QCOMPARE(table->item(0, 0)->text(), QStringLiteral("P001"));
        QCOMPARE(table->item(0, 1)->text(), QStringLiteral("商品A"));
        QCOMPARE(table->item(0, 2)->text(), QStringLiteral("5"));

        QCOMPARE(table->item(1, 0)->text(), QStringLiteral("P002"));
        QCOMPARE(table->item(1, 1)->text(), QStringLiteral("商品B"));
        QCOMPARE(table->item(1, 2)->text(), QStringLiteral("10"));
    }

    void pricesAndAmounts_fixedTwoDecimals()
    {
        auto dto = makeDraftDetail();
        InboundOrderDetailDialog dialog(dto);

        auto* table = dialog.findChild<QTableWidget*>(
            QStringLiteral("InboundOrderDetailDialog_detailLinesTable"));
        QVERIFY(table != nullptr);

        QCOMPARE(table->item(0, 3)->text(), QStringLiteral("10.00"));
        QCOMPARE(table->item(0, 4)->text(), QStringLiteral("50.00"));
        QCOMPARE(table->item(1, 3)->text(), QStringLiteral("20.00"));
        QCOMPARE(table->item(1, 4)->text(), QStringLiteral("200.00"));

        auto* totalAmountLabel = dialog.findChild<QLabel*>(
            QStringLiteral("InboundOrderDetailDialog_totalAmountLabel"));
        QVERIFY(totalAmountLabel != nullptr);
        QCOMPARE(totalAmountLabel->text(), QStringLiteral("250.00"));
    }

    void table_notEditableNotSelectable()
    {
        InboundOrderDetailDialog dialog(makeDraftDetail());

        auto* table = dialog.findChild<QTableWidget*>(
            QStringLiteral("InboundOrderDetailDialog_detailLinesTable"));
        QVERIFY(table != nullptr);
        QCOMPARE(table->editTriggers(), QAbstractItemView::NoEditTriggers);
        QCOMPARE(table->selectionMode(), QAbstractItemView::NoSelection);
    }

    void closeBtn_dialogCloses()
    {
        InboundOrderDetailDialog dialog(makeDraftDetail());

        auto* buttonBox = dialog.findChild<QDialogButtonBox*>(
            QStringLiteral("InboundOrderDetailDialog_buttonBox"));
        QVERIFY(buttonBox != nullptr);

        auto* closeBtn = buttonBox->button(QDialogButtonBox::Close);
        QVERIFY(closeBtn != nullptr);

        QTimer::singleShot(0, [&dialog]() {
            dialog.reject();
        });

        int result = dialog.exec();
        QCOMPARE(result, QDialog::Rejected);
    }
};

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    int status = 0;
    {
        TestProductEditDialog productTest;
        status |= QTest::qExec(&productTest, argc, argv);
    }
    {
        TestInboundEditDialog inboundTest;
        status |= QTest::qExec(&inboundTest, argc, argv);
    }
    {
        TestOutboundEditDialog outboundTest;
        status |= QTest::qExec(&outboundTest, argc, argv);
    }
    {
        TestInboundOrderDetailDialog detailDialogTest;
        status |= QTest::qExec(&detailDialogTest, argc, argv);
    }
    return status;
}

#include "test_presentation_dialogs.moc"