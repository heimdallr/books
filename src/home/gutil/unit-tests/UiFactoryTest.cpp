#include <QApplication>
#include <QPushButton>

#include <gtest/gtest.h>

#include "gutil/di_gutil.h"
#include "gutil/interface/IUiFactory.h"
#include "gutil/mock/MockDialog.h"
#include "gutil/mock/MockParentWidgetProvider.h"
#include "mock/util/MockSettings.h"
#include "unit-test-util/di.h"

namespace {

using namespace HomeCompa::Test;
using namespace HomeCompa::Util::Test;
using namespace HomeCompa::Util;
using namespace HomeCompa;

#define UI_FACTORY_TEST_MOCK_ITEMS_X_MACRO      \
UI_FACTORY_TEST_MOCK_ITEM(Settings)             \
UI_FACTORY_TEST_MOCK_ITEM(MessageBox)           \
UI_FACTORY_TEST_MOCK_ITEM(InputDialog)          \
UI_FACTORY_TEST_MOCK_ITEM(FontDialog)           \
UI_FACTORY_TEST_MOCK_ITEM(ColorDialog)          \
UI_FACTORY_TEST_MOCK_ITEM(FileDialog)           \
UI_FACTORY_TEST_MOCK_ITEM(ParentWidgetProvider)

struct UiFactoryTest : testing::Test
{
#define UI_FACTORY_TEST_MOCK_ITEM(NAME) std::shared_ptr<testing::StrictMock<Mock##NAME>> m_##NAME = std::make_shared<testing::StrictMock<Mock##NAME>>();
	UI_FACTORY_TEST_MOCK_ITEMS_X_MACRO
#undef UI_FACTORY_TEST_MOCK_ITEM

	std::shared_ptr<IUiFactory> factory;

	DI di { [this](Hypodermic::ContainerBuilder& builder, auto& container) {
		DiGUtil(builder, container);
#define UI_FACTORY_TEST_MOCK_ITEM(NAME) builder.registerInstance(m_##NAME).as<I##NAME>();
		UI_FACTORY_TEST_MOCK_ITEMS_X_MACRO
#undef UI_FACTORY_TEST_MOCK_ITEM
	} };

	void SetUp() override
	{
		factory = di.Resolve<IUiFactory>();
		ASSERT_TRUE(!!factory);
	}

	DialogInitializer PrepareTestShow(const QMessageBox::Icon icon, const QMessageBox::StandardButtons buttons, const QMessageBox::StandardButton defaultButton, const QMessageBox::StandardButton clicked)
	{
		DialogInitializer ini { "text", buttons, defaultButton };
		EXPECT_CALL(*m_MessageBox, SetIcon(icon));
		EXPECT_CALL(*m_MessageBox, SetTitle);
		EXPECT_CALL(*m_MessageBox, SetText(QString { "text" }));
		EXPECT_CALL(*m_MessageBox, SetButtons(buttons));
		EXPECT_CALL(*m_MessageBox, SetDefaultButton(testing::Matcher<QMessageBox::StandardButton>(defaultButton)));
		EXPECT_CALL(*m_MessageBox, GetWidget).WillOnce(testing::Return(nullptr));
		EXPECT_CALL(*m_MessageBox, Show);
		EXPECT_CALL(*m_MessageBox, Exec).WillOnce(testing::Return(clicked));
		return ini;
	}
};

TEST_F(UiFactoryTest, Create)
{
	SUCCEED();
}

TEST_F(UiFactoryTest, GetParentObject)
{
	EXPECT_CALL(*m_ParentWidgetProvider, GetWidget).WillOnce(testing::Return(nullptr));
	EXPECT_FALSE(factory->GetParentObject());

	QWidget object;
	EXPECT_CALL(*m_ParentWidgetProvider, GetWidget).WillOnce(testing::Return(nullptr));
	EXPECT_EQ(factory->GetParentObject(&object), &object);

	EXPECT_CALL(*m_ParentWidgetProvider, GetWidget).WillOnce(testing::Return(&object));
	EXPECT_EQ(factory->GetParentObject(), &object);

	EXPECT_CALL(*m_ParentWidgetProvider, GetWidget).WillOnce(testing::Return(&object));
	EXPECT_EQ(factory->GetParentObject(&object), &object);
}

TEST_F(UiFactoryTest, GetParentWidget)
{
	EXPECT_CALL(*m_ParentWidgetProvider, GetWidget).WillOnce(testing::Return(nullptr));
	EXPECT_FALSE(factory->GetParentWidget());

	QWidget widget;
	EXPECT_CALL(*m_ParentWidgetProvider, GetWidget).WillOnce(testing::Return(nullptr));
	EXPECT_FALSE(factory->GetParentWidget(&widget));

	EXPECT_CALL(*m_ParentWidgetProvider, GetWidget).WillOnce(testing::Return(&widget));
	EXPECT_EQ(factory->GetParentWidget(), &widget);

	EXPECT_CALL(*m_ParentWidgetProvider, GetWidget).WillOnce(testing::Return(&widget));
	EXPECT_EQ(factory->GetParentWidget(&widget), &widget);
}

TEST_F(UiFactoryTest, GetParentWidgetFontSize)
{
	EXPECT_CALL(*m_ParentWidgetProvider, GetWidget).WillOnce(testing::Return(nullptr));
	EXPECT_EQ(factory->GetParentWidgetFontSize(), QApplication::font().pointSize());

	QWidget widget;
	QFont   font;
	font.setPointSize(42);
	widget.setFont(font);
	EXPECT_CALL(*m_ParentWidgetProvider, GetWidget).WillOnce(testing::Return(&widget));
	EXPECT_EQ(factory->GetParentWidgetFontSize(), 42);
}

TEST_F(UiFactoryTest, ShowCustomDialog)
{
	QPushButton destructiveBtn, resetBtn;
	EXPECT_CALL(*m_MessageBox, SetIcon(QMessageBox::Icon::Information));
	EXPECT_CALL(*m_MessageBox, SetTitle(QString { "title" }));
	EXPECT_CALL(*m_MessageBox, SetText(QString { "text" }));
	EXPECT_CALL(*m_MessageBox, SetDetailedText(QString { "detailed text" }));
	EXPECT_CALL(*m_MessageBox, AddButton).WillOnce(testing::Return(&destructiveBtn)).WillOnce(testing::Return(&resetBtn));
	EXPECT_CALL(*m_MessageBox, GetWidget).WillOnce(testing::Return(nullptr));
	EXPECT_CALL(*m_MessageBox, Show);
	EXPECT_CALL(*m_MessageBox, Exec).WillOnce(testing::Return(0));
	EXPECT_CALL(*m_MessageBox, GetClickedButton).WillOnce(testing::Return(nullptr));
	const auto clickedRole = factory->ShowCustomDialog(
		QMessageBox::Icon::Information,
		"title",
		"text",
		{
			{ QMessageBox::DestructiveRole, "Destructive" },
			{       QMessageBox::ResetRole,       "Reset" },
	},
		QMessageBox::RejectRole,
		"detailed text"
	);
	EXPECT_EQ(clickedRole, QMessageBox::NoRole);
}

TEST_F(UiFactoryTest, ShowCustomDialogWithParent)
{
	QWidget parent;
	new QWidget(&parent);
	QPushButton destructiveBtn, resetBtn;

	EXPECT_CALL(*m_MessageBox, SetIcon(QMessageBox::Icon::Information));
	EXPECT_CALL(*m_MessageBox, SetTitle(QString { "title" }));
	EXPECT_CALL(*m_MessageBox, SetText(QString { "text" }));
	EXPECT_CALL(*m_MessageBox, SetDetailedText(QString { "detailed text" }));
	EXPECT_CALL(*m_MessageBox, AddButton).WillOnce(testing::Return(&destructiveBtn)).WillOnce(testing::Return(&resetBtn));
	EXPECT_CALL(*m_MessageBox, SetDefaultButton(testing::Matcher<QPushButton*>(&destructiveBtn)));
	EXPECT_CALL(*m_MessageBox, GetWidget).WillOnce(testing::Return(&parent));
	EXPECT_CALL(*m_MessageBox, Show);
	EXPECT_CALL(*m_MessageBox, Exec).WillOnce(testing::Return(0));
	EXPECT_CALL(*m_MessageBox, GetClickedButton).WillOnce(testing::Return(&resetBtn));
	const auto clickedRole = factory->ShowCustomDialog(
		QMessageBox::Icon::Information,
		"title",
		"text",
		{
			{ QMessageBox::DestructiveRole, "Destructive" },
			{       QMessageBox::ResetRole,       "Reset" },
	},
		QMessageBox::DestructiveRole,
		"detailed text"
	);
	EXPECT_EQ(clickedRole, QMessageBox::ResetRole);
}

TEST_F(UiFactoryTest, ShowQuestion0)
{
	auto ini = PrepareTestShow(QMessageBox::Icon::Question, QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel, QMessageBox::Cancel, QMessageBox::Yes);
	EXPECT_EQ(factory->ShowQuestion(ini), QMessageBox::Yes);
}

TEST_F(UiFactoryTest, ShowQuestion1)
{
	std::ignore = PrepareTestShow(QMessageBox::Icon::Question, QMessageBox::Abort | QMessageBox::Retry, QMessageBox::Retry, QMessageBox::Abort);
	EXPECT_EQ(factory->ShowQuestion("text", QMessageBox::Abort | QMessageBox::Retry, QMessageBox::Retry), QMessageBox::Abort);
}

TEST_F(UiFactoryTest, ShowWarinig0)
{
	auto ini = PrepareTestShow(QMessageBox::Icon::Warning, QMessageBox::Ok, QMessageBox::Ok, QMessageBox::Ok);
	EXPECT_EQ(factory->ShowWarning(ini), QMessageBox::Ok);
}

TEST_F(UiFactoryTest, ShowWarinig1)
{
	std::ignore = PrepareTestShow(QMessageBox::Icon::Warning, QMessageBox::Save | QMessageBox::Discard | QMessageBox::Ignore, QMessageBox::Save, QMessageBox::Ignore);
	EXPECT_EQ(factory->ShowWarning("text", QMessageBox::Save | QMessageBox::Discard | QMessageBox::Ignore, QMessageBox::Save), QMessageBox::Ignore);
}

TEST_F(UiFactoryTest, ShowInfo)
{
	std::ignore = PrepareTestShow(QMessageBox::Icon::Information, QMessageBox::Ok, QMessageBox::NoButton, QMessageBox::Ok);
	EXPECT_NO_THROW(factory->ShowInfo("text"));
}

TEST_F(UiFactoryTest, ShowError)
{
	std::ignore = PrepareTestShow(QMessageBox::Icon::Critical, QMessageBox::Ok, QMessageBox::NoButton, QMessageBox::Ok);
	EXPECT_NO_THROW(factory->ShowError("text"));
}

TEST_F(UiFactoryTest, GetText)
{
	EXPECT_CALL(*m_InputDialog, SetWindowTitle(QString { "title" }));
	EXPECT_CALL(*m_InputDialog, SetLabelText(QString { "label" }));
	EXPECT_CALL(*m_InputDialog, SetTextValue(QString { "init text" }));
	EXPECT_CALL(*m_InputDialog, SetTextEchoMode(QLineEdit::EchoMode::Password));
	EXPECT_CALL(*m_InputDialog, GetDialog).WillOnce(testing::Return(nullptr));
	EXPECT_CALL(*m_InputDialog, Exec).WillOnce(testing::Return(QDialog::Accepted));
	EXPECT_CALL(*m_InputDialog, GetTextValue).WillOnce(testing::Return("text result"));
	EXPECT_EQ(factory->GetText("title", "label", "init text", {}, QLineEdit::EchoMode::Password), "text result");
}

TEST_F(UiFactoryTest, GetFont)
{
	EXPECT_CALL(*m_FontDialog, GetFont).WillOnce(testing::Return(nullptr));
	EXPECT_FALSE(!!factory->GetFont("title", {}));

	EXPECT_CALL(*m_FontDialog, GetFont).WillOnce(testing::Return(std::make_shared<QFont>()));
	EXPECT_TRUE(!!factory->GetFont("title", {}));
}

TEST_F(UiFactoryTest, GeColor)
{
	EXPECT_CALL(*m_ColorDialog, GetColor).WillOnce(testing::Return(std::nullopt));
	EXPECT_FALSE(!!factory->GetColor("title"));

	EXPECT_CALL(*m_ColorDialog, GetColor).WillOnce(testing::Return(std::optional { QColor(Qt::darkMagenta) }));
	const auto color = factory->GetColor("title");
	ASSERT_TRUE(!!color);
	EXPECT_EQ(*color, Qt::darkMagenta);
}

TEST_F(UiFactoryTest, GetOpenFileNames)
{
	EXPECT_CALL(*m_FileDialog, GetOpenFileNames).WillOnce(testing::Return(QStringList {}));
	EXPECT_TRUE(factory->GetOpenFileNames("key", "title", "*.txt", "temp").isEmpty());

	EXPECT_CALL(*m_Settings, Set(testing::_, QVariant { QString { "temp/42.txt" } }, true));
	EXPECT_CALL(*m_FileDialog, GetOpenFileNames).WillOnce(testing::Return(QStringList {} << "temp/42.txt" << "temp/5.txt" << "temp/1.txt"));
	EXPECT_EQ(factory->GetOpenFileNames("key", "title", "*.txt", "temp").count(), 3);

	EXPECT_CALL(*m_Settings, Get(testing::_, testing::Matcher<const QVariant&>(testing::_))).WillOnce(testing::Return(QString { "temp" }));
	EXPECT_CALL(*m_Settings, Set(testing::_, QVariant { QString { "temp/42.txt" } }, true));
	EXPECT_CALL(*m_FileDialog, GetOpenFileNames).WillOnce(testing::Return(QStringList {} << "temp/42.txt" << "temp/abc.txt"));
	EXPECT_EQ(factory->GetOpenFileNames("key", "title", "*.txt").count(), 2);
}

TEST_F(UiFactoryTest, GetOpenFileName)
{
	EXPECT_CALL(*m_FileDialog, GetOpenFileName).WillOnce(testing::Return(QString {}));
	EXPECT_TRUE(factory->GetOpenFileName("key", "title", "*.txt", "temp").isEmpty());

	EXPECT_CALL(*m_Settings, Set(testing::_, QVariant { QString { "temp/42.txt" } }, true));
	EXPECT_CALL(*m_FileDialog, GetOpenFileName).WillOnce(testing::Return(QString { "temp/42.txt" }));
	EXPECT_EQ(factory->GetOpenFileName("key", "title", "*.txt", "temp"), "temp/42.txt");
}

TEST_F(UiFactoryTest, GetSaveFileName)
{
	EXPECT_CALL(*m_FileDialog, GetSaveFileName).WillOnce(testing::Return(QString {}));
	EXPECT_TRUE(factory->GetSaveFileName("key", "title", "*.txt", "temp").isEmpty());

	EXPECT_CALL(*m_Settings, Set(testing::_, QVariant { QString { "temp/42.txt" } }, true));
	EXPECT_CALL(*m_FileDialog, GetSaveFileName).WillOnce(testing::Return(QString { "temp/42.txt" }));
	EXPECT_EQ(factory->GetSaveFileName("key", "title", "*.txt", "temp"), "temp/42.txt");
}

TEST_F(UiFactoryTest, GetExistingDirectory)
{
	EXPECT_CALL(*m_FileDialog, GetExistingDirectory).WillOnce(testing::Return(QString {}));
	EXPECT_TRUE(factory->GetExistingDirectory("key", "title", "temp").isEmpty());

	EXPECT_CALL(*m_Settings, Set(testing::_, QVariant { QString { "temp/42.txt" } }, true));
	EXPECT_CALL(*m_FileDialog, GetExistingDirectory).WillOnce(testing::Return(QString { "temp/42.txt" }));
	EXPECT_EQ(factory->GetExistingDirectory("key", "title", "temp"), "temp/42.txt");
}

} // namespace
