#include <QCheckBox>
#include <QEventLoop>

#include <gtest/gtest.h>

#include "gutil/di_gutil.h"
#include "gutil/interface/IDialog.h"
#include "gutil/mock/MockDialog.h"
#include "gutil/mock/MockParentWidgetProvider.h"
#include "mock/util/MockSettings.h"
#include "unit-test-util/di.h"

namespace {

using namespace HomeCompa::Util::Test;
using namespace HomeCompa::Test;
using namespace HomeCompa::Util;
using namespace HomeCompa;

#define DIALOG_TEST_MOCK_ITEMS_X_MACRO      \
DIALOG_TEST_MOCK_ITEM(Settings)             \
DIALOG_TEST_MOCK_ITEM(InputDialog)          \
DIALOG_TEST_MOCK_ITEM(MessageBox)           \
DIALOG_TEST_MOCK_ITEM(ParentWidgetProvider)

template <typename T>
consteval QMessageBox::Icon GetIcon() noexcept = delete;

template <>
consteval QMessageBox::Icon GetIcon<IErrorDialog>() noexcept
{
	return QMessageBox::Critical;
}

template <>
consteval QMessageBox::Icon GetIcon<IInfoDialog>() noexcept
{
	return QMessageBox::Information;
}

template <>
consteval QMessageBox::Icon GetIcon<IQuestionDialog>() noexcept
{
	return QMessageBox::Question;
}

template <>
consteval QMessageBox::Icon GetIcon<IWarningDialog>() noexcept
{
	return QMessageBox::Warning;
}

template <typename>
QWidget* GetParentWidget(QWidget* widget)
{
	return widget;
}

template <>
QWidget* GetParentWidget<IInfoDialog>(QWidget*)
{
	return nullptr;
}

struct DialogTestBase : testing::Test
{
#define DIALOG_TEST_MOCK_ITEM(NAME) std::shared_ptr<testing::StrictMock<Mock##NAME>> m_##NAME = std::make_shared<testing::StrictMock<Mock##NAME>>();
	DIALOG_TEST_MOCK_ITEMS_X_MACRO
#undef DIALOG_TEST_MOCK_ITEM

	DI di { [this](Hypodermic::ContainerBuilder& builder, auto& container) {
		DiGUtil(builder, container);
#define DIALOG_TEST_MOCK_ITEM(NAME) builder.registerInstance(m_##NAME).as<I##NAME>();
		DIALOG_TEST_MOCK_ITEMS_X_MACRO
#undef DIALOG_TEST_MOCK_ITEM
	} };

	void TearDown() override
	{
	}

	void InputTextDialogGetTextTest(QVariant geometry) const
	{
		QDialog impl;
		impl.setGeometry(0, 0, 100, 100);

		QEventLoop eventLoop;

		const auto dialog = di.Resolve<IInputTextDialog>();
		ASSERT_TRUE(dialog);

		EXPECT_CALL(*m_InputDialog, SetWindowTitle);
		EXPECT_CALL(*m_InputDialog, SetLabelText);
		EXPECT_CALL(*m_InputDialog, SetTextEchoMode);
		EXPECT_CALL(*m_InputDialog, SetTextValue);
		EXPECT_CALL(*m_InputDialog, SetComboBoxItems).WillOnce([](const QStringList& items) {
			EXPECT_EQ(items.front(), "item1");
			EXPECT_EQ(items.back(), "item2");
		});
		EXPECT_CALL(*m_InputDialog, GetTextValue).WillOnce(testing::Return("hi!"));
		EXPECT_CALL(*m_InputDialog, GetDialog).WillOnce(testing::Return(&impl));
		EXPECT_CALL(*m_InputDialog, Exec).WillOnce(testing::Return(QDialog::Accepted));
		EXPECT_EQ(dialog->GetText("test title", "test label", "test text", { "item1", "item2" }), "hi!");

		EXPECT_CALL(*m_Settings, Set);
		EXPECT_CALL(*m_Settings, Get(testing::_, testing::Matcher<const QVariant&>(testing::_))).WillOnce([&, geometry = std::move(geometry)](const auto&, const auto&) {
			eventLoop.exit();
			return geometry;
		});
		impl.accept();

		eventLoop.exec();
	}
};

TEST_F(DialogTestBase, InputTextDialogGetText)
{
	InputTextDialogGetTextTest(QRect(10, 20, 30, 40));
	InputTextDialogGetTextTest({});
}

template <typename T>
struct DialogTest : DialogTestBase
{
	void PerformShowTest() const
	{
		const auto dialog = di.Resolve<T>();
		ASSERT_TRUE(dialog);
		DialogInitializer initializer { .text = "test text" };

		EXPECT_CALL(*m_MessageBox, SetIcon).WillOnce([](const auto icon) {
			const auto typedIcon = GetIcon<T>();
			EXPECT_EQ(icon, typedIcon);
		});
		EXPECT_CALL(*m_MessageBox, SetTitle);
		EXPECT_CALL(*m_MessageBox, SetText(QString { "test text" }));
		EXPECT_CALL(*m_MessageBox, SetButtons(QMessageBox::StandardButtons { QMessageBox::Ok }));
		EXPECT_CALL(*m_MessageBox, SetDefaultButton(testing::Matcher<QMessageBox::StandardButton>(QMessageBox::NoButton)));
		EXPECT_CALL(*m_MessageBox, Show);
		EXPECT_CALL(*m_MessageBox, GetWidget).WillOnce(testing::Return(nullptr));
		EXPECT_CALL(*m_MessageBox, Exec).WillOnce(testing::Return(42));
		EXPECT_EQ(dialog->Show(initializer), 42);
	}

	void PerformCheckBoxTest() const
	{
		QCheckBox checkBox;
		checkBox.setChecked(false);

		auto* widget = new QWidget(GetParentWidget<T>(&checkBox));

		auto dialog = di.Resolve<T>();
		ASSERT_TRUE(dialog);
		DialogInitializer initializer { .text = "test text", .buttons = { QMessageBox::Yes | QMessageBox::YesToAll | QMessageBox::No }, .defaultButton = QMessageBox::No, .checkboxText = "checkbox test" };

		EXPECT_CALL(*m_MessageBox, SetIcon).WillOnce([](const auto icon) {
			const auto typedIcon = GetIcon<T>();
			EXPECT_EQ(icon, typedIcon);
		});
		EXPECT_CALL(*m_MessageBox, SetTitle);
		EXPECT_CALL(*m_MessageBox, SetText(QString { "test text" }));
		EXPECT_CALL(*m_MessageBox, SetButtons(QMessageBox::StandardButtons { QMessageBox::Yes | QMessageBox::YesToAll | QMessageBox::No }));
		EXPECT_CALL(*m_MessageBox, SetDefaultButton(testing::Matcher<QMessageBox::StandardButton>(QMessageBox::No)));
		EXPECT_CALL(*m_MessageBox, AddCheckBox).WillOnce([&](const QString& checkBoxText) {
			EXPECT_EQ(checkBoxText, "checkbox test");
			return &checkBox;
		});
		EXPECT_CALL(*m_MessageBox, Show);
		EXPECT_CALL(*m_MessageBox, GetWidget).WillOnce(testing::Return(widget));
		EXPECT_CALL(*m_MessageBox, Exec).WillOnce(testing::Return(42));
		EXPECT_EQ(dialog->Show(initializer), 42);

		EXPECT_FALSE(!!initializer.checked);
		checkBox.setChecked(true);
		ASSERT_TRUE(!!initializer.checked);
		EXPECT_TRUE(*initializer.checked);
		checkBox.setChecked(false);
		EXPECT_FALSE(*initializer.checked);
	}

	void PerformGetTextTest() const
	{
		const auto dialog = di.Resolve<T>();
		ASSERT_TRUE(dialog);
		EXPECT_THROW(std::ignore = dialog->GetText("test title", "test label"), std::runtime_error);
	}
};

template <>
struct DialogTest<IInputTextDialog> : DialogTestBase
{
	void PerformShowTest() const
	{
		const auto dialog = di.Resolve<IInputTextDialog>();
		ASSERT_TRUE(dialog);
		DialogInitializer initializer { .text = "test text" };
		EXPECT_THROW(std::ignore = dialog->Show(initializer), std::runtime_error);
	}

	static void PerformCheckBoxTest()
	{
		SUCCEED();
	}

	void PerformGetTextTest() const
	{
		const auto dialog = di.Resolve<IInputTextDialog>();
		ASSERT_TRUE(dialog);

		EXPECT_CALL(*m_InputDialog, SetWindowTitle);
		EXPECT_CALL(*m_InputDialog, SetLabelText);
		EXPECT_CALL(*m_InputDialog, SetTextEchoMode);
		EXPECT_CALL(*m_InputDialog, SetTextValue);
		EXPECT_CALL(*m_InputDialog, GetDialog).WillOnce(testing::Return(nullptr));
		EXPECT_CALL(*m_InputDialog, Exec).WillOnce(testing::Return(QDialog::Rejected));
		EXPECT_TRUE(dialog->GetText("test title", "test label", "test text").isEmpty());
	}
};

template <typename... Ts>
struct TypeList
{
	using GTestTypes = testing::Types<Ts...>;
};

template <typename... Ts1, typename... Ts2>
constexpr auto operator+(TypeList<Ts1...>, TypeList<Ts2...>)
{
	return TypeList<Ts1..., Ts2...> {};
}

using DialogTypes = typename decltype(
    TypeList<>{}
#define STANDARD_DIALOG_ITEM(NAME) + TypeList<I##NAME##Dialog>{}
    STANDARD_DIALOG_ITEMS_X_MACRO
#undef STANDARD_DIALOG_ITEM
)::GTestTypes;

struct TestNameGenerator
{
	template <typename T>
	static constexpr std::string GetName(int)
	{
#define STANDARD_DIALOG_ITEM(NAME) if constexpr (std::is_same_v<T, I##NAME##Dialog>) return #NAME;
		STANDARD_DIALOG_ITEMS_X_MACRO
#undef STANDARD_DIALOG_ITEM
	}
};

TYPED_TEST_SUITE(DialogTest, DialogTypes, TestNameGenerator);

TYPED_TEST(DialogTest, DialogShow)
{
	DialogTest<TypeParam>::PerformShowTest();
}

TYPED_TEST(DialogTest, DialogCheckBox)
{
	DialogTest<TypeParam>::PerformCheckBoxTest();
}

TYPED_TEST(DialogTest, DialogGetText)
{
	DialogTest<TypeParam>::PerformGetTextTest();
}

} // namespace
