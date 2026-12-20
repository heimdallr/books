#include "DataItem.h"

#include <ranges>

#include "interface/constants/Enums.h"
#include "interface/localization.h"

#include "util/StrUtil.h"

#include "QtTypes.h"

using namespace HomeCompa::Flibrary;

namespace {

const QString               EMPTY_STRING;
constexpr BookItem::Mapping FULL { BookItem::ALL };

} // namespace

DataItem::DataItem(const size_t columnCount, IDataItem* parent)
	: m_parent(parent)
	, m_data(columnCount)
{
}

IDataItem* DataItem::GetParent() noexcept
{
	return m_parent;
}

IDataItem::Ptr& DataItem::AppendChild(Ptr child)
{
	auto* typed     = child->To<DataItem>();
	typed->m_parent = this;
	typed->m_row    = GetChildCount();
	return m_children.emplace_back(std::move(child));
}

void DataItem::RemoveChild(size_t row, size_t count)
{
	assert(!m_children.empty());
	if (row == INVALID_INDEX)
	{
		row   = GetChildCount() - 1;
		count = 1;
	}

	m_children.erase(std::next(std::begin(m_children), static_cast<ptrdiff_t>(row)), std::next(std::begin(m_children), static_cast<ptrdiff_t>(row + count)));
	std::for_each(std::next(std::begin(m_children), static_cast<ptrdiff_t>(row)), std::end(m_children), [&](const auto& item) {
		item->template To<DataItem>()->m_row -= count;
	});
}

void DataItem::RemoveAllChildren()
{
	m_children.clear();
}

void DataItem::SetChildren(std::vector<Ptr> children) noexcept
{
	m_children = std::move(children);
	for (auto&& [child, index] : std::views::zip(m_children, std::views::iota(0)))
	{
		auto* typedChild     = child->To<DataItem>();
		typedChild->m_parent = this;
		typedChild->m_row    = index;
	}
}

IDataItem::Ptr DataItem::GetChild(const size_t row) const noexcept
{
	return row < GetChildCount() ? m_children[row] : Ptr {};
}

size_t DataItem::GetChildCount() const noexcept
{
	return m_children.size();
}

size_t DataItem::GetRow() const noexcept
{
	return m_row;
}

bool DataItem::IsRemoved() const noexcept
{
	return m_removed;
}

void DataItem::SetRemoved(const bool value) noexcept
{
	m_removed = value;
}

int DataItem::RemapColumn(const int column) const noexcept
{
	return column;
}

int DataItem::GetColumnCount() const noexcept
{
	return static_cast<int>(std::size(m_data));
}

const QString& DataItem::GetData(const int column) const noexcept
{
	return GetRawData(RemapColumn(column));
}

const QString& DataItem::GetRawData(const int column) const noexcept
{
	return column >= 0 && column < static_cast<int>(std::size(m_data)) ? m_data[static_cast<size_t>(column)] : EMPTY_STRING;
}

const QString& DataItem::GetId() const noexcept
{
	return m_id;
}

IDataItem& DataItem::SetId(QString id) noexcept
{
	m_id = std::move(id);
	return *this;
}

IDataItem::Flags DataItem::GetFlags() const noexcept
{
	return m_flags;
}

IDataItem& DataItem::SetFlags(const Flags flags) noexcept
{
	m_flags = flags;
	return *this;
}

IDataItem& DataItem::SetData(QString value, const int column) noexcept
{
	assert(column >= 0 && column < static_cast<int>(std::size(m_data)));
	m_data[static_cast<size_t>(column)] = std::move(value);
	return *this;
}

Qt::CheckState DataItem::GetCheckState() const noexcept
{
	assert(false);
	return Qt::Unchecked;
}

void DataItem::SetCheckState(const Qt::CheckState /*state*/) noexcept
{
}

void DataItem::Reduce()
{
}

IDataItem::Ptr DataItem::FindChild(const std::function<bool(const IDataItem&)>& functor) const
{
	const auto it = std::ranges::find_if(m_children, [&](const auto& item) {
		return functor(*item);
	});
	return it == m_children.end() ? Ptr {} : *it;
}

void DataItem::SortChildren(const std::function<bool(const IDataItem& lhs, const IDataItem& rhs)>& comparer)
{
	std::ranges::sort(m_children, [&](const auto& lhs, const auto& rhs) {
		return comparer(*lhs, *rhs);
	});
}

DataItem* DataItem::ToDataItem() noexcept
{
	return this;
}

NavigationItem::NavigationItem(IDataItem* parent)
	: DataItem(Column::Last, parent)
{
}

IDataItem::Ptr NavigationItem::Create(IDataItem* parent)
{
	return std::make_shared<NavigationItem>(parent);
}

NavigationItem* NavigationItem::ToNavigationItem() noexcept
{
	return this;
}

ItemType NavigationItem::GetType() const noexcept
{
	return ItemType::Navigation;
}

IDataItem::Ptr NavigationItem::Clone() const
{
	return std::make_shared<NavigationItem>(*this);
}

NavigationMode NavigationItem::GetNavigationMode() const noexcept
{
	return m_navigationMode;
}

void NavigationItem::SetNavigationMode(const NavigationMode navigationMode) noexcept
{
	m_navigationMode = navigationMode;
}

IDataItem::Ptr SettingsItem::Create(IDataItem* parent)
{
	return std::make_shared<SettingsItem>(parent);
}

SettingsItem::SettingsItem(IDataItem* parent)
	: DataItem(Column::Last, parent)
{
}

SettingsItem* SettingsItem::ToSettingsItem() noexcept
{
	return this;
}

ItemType SettingsItem::GetType() const noexcept
{
	return ItemType::Navigation;
}

IDataItem::Ptr SettingsItem::Clone() const
{
	return std::make_shared<SettingsItem>(*this);
}

GenreItem::GenreItem(IDataItem* parent)
	: DataItem(Column::Last, parent)
{
}

IDataItem::Ptr GenreItem::Create(IDataItem* parent)
{
	return std::make_shared<GenreItem>(parent);
}

GenreItem* GenreItem::ToGenreItem() noexcept
{
	return this;
}

ItemType GenreItem::GetType() const noexcept
{
	return ItemType::Navigation;
}

IDataItem::Ptr GenreItem::Clone() const
{
	return std::make_shared<GenreItem>(*this);
}

AuthorItem::AuthorItem(IDataItem* parent)
	: DataItem(Column::Last, parent)
{
}

IDataItem::Ptr AuthorItem::Create(IDataItem* parent)
{
	return std::make_shared<AuthorItem>(parent);
}

AuthorItem* AuthorItem::ToAuthorItem() noexcept
{
	return this;
}

void AuthorItem::Reduce()
{
	QString last   = GetRawData(Column::LastName);
	QString first  = GetRawData(Column::FirstName);
	QString middle = GetRawData(Column::MiddleName);

	for (int i = 0; i < 2; ++i)
	{
		if (!last.isEmpty())
			break;

		last   = std::move(first);
		first  = std::move(middle);
		middle = QString {};
	}

	if (last.isEmpty())
		last = Loc::Tr(Loc::Ctx::ERROR_CTX, Loc::AUTHOR_NOT_SPECIFIED);

	auto name = last;

	const auto append = [&](const QString& str) {
		if (str.isEmpty())
			return;

		Util::AppendTitle(name, First(str, 1) + ".");
	};

	append(first);
	append(middle);

	SetData(name);
}

ItemType AuthorItem::GetType() const noexcept
{
	return ItemType::Navigation;
}

IDataItem::Ptr AuthorItem::Clone() const
{
	return std::make_shared<AuthorItem>(*this);
}

IDataItem::Ptr SeriesItem::Create(IDataItem* parent)
{
	return std::make_shared<SeriesItem>(parent);
}

SeriesItem::SeriesItem(IDataItem* parent)
	: DataItem(Column::Last, parent)
{
}

SeriesItem* SeriesItem::ToSeriesItem() noexcept
{
	return this;
}

ItemType SeriesItem::GetType() const noexcept
{
	return ItemType::Navigation;
}

IDataItem::Ptr SeriesItem::Clone() const
{
	return std::make_shared<SeriesItem>(*this);
}

IDataItem::Ptr ReviewItem::Create(IDataItem* parent)
{
	return std::make_shared<ReviewItem>(parent);
}

ReviewItem::ReviewItem(IDataItem* parent)
	: DataItem(Column::Last, parent)
{
}

ReviewItem* ReviewItem::ToReviewItem() noexcept
{
	return this;
}

ItemType ReviewItem::GetType() const noexcept
{
	return ItemType::Books;
}

IDataItem::Ptr ReviewItem::Clone() const
{
	return std::make_shared<ReviewItem>(*this);
}

const BookItem::Mapping* BookItem::mapping = &FULL;

BookItem::BookItem(IDataItem* parent, const size_t additionalFieldCount)
	: DataItem(Column::Last + additionalFieldCount, parent)
{
}

IDataItem::Ptr BookItem::Create(IDataItem* parent, const size_t additionalFieldCount)
{
	return std::make_shared<BookItem>(parent, additionalFieldCount);
}

int BookItem::Remap(const int column) noexcept
{
	return mapping->columns[static_cast<size_t>(column)];
}

int BookItem::RemapColumn(const int column) const noexcept
{
	return Remap(column);
}

int BookItem::GetColumnCount() const noexcept
{
	return static_cast<int>(mapping->size);
}

BookItem* BookItem::ToBookItem() noexcept
{
	return this;
}

Qt::CheckState BookItem::GetCheckState() const noexcept
{
	return checkState;
}

void BookItem::SetCheckState(const Qt::CheckState state) noexcept
{
	checkState = state;
}

ItemType BookItem::GetType() const noexcept
{
	return ItemType::Books;
}

IDataItem::Ptr BookItem::Clone() const
{
	return std::make_shared<BookItem>(*this);
}

IDataItem::Ptr MenuItem::Create(IDataItem* parent)
{
	return std::make_shared<MenuItem>(parent);
}

MenuItem::MenuItem(IDataItem* parent)
	: DataItem(Column::Last, parent)
{
}

MenuItem* MenuItem::ToMenuItem() noexcept
{
	return this;
}

ItemType MenuItem::GetType() const noexcept
{
	assert(false && "unexpected call");
	return ItemType::Unknown;
}

IDataItem::Ptr MenuItem::Clone() const
{
	return std::make_shared<MenuItem>(*this);
}

namespace HomeCompa::Flibrary {

QString GetAuthorFull(const IDataItem& author)
{
	auto result = author.GetData(AuthorItem::Column::LastName);
	Util::AppendTitle(result, author.GetData(AuthorItem::Column::FirstName));
	Util::AppendTitle(result, author.GetData(AuthorItem::Column::MiddleName));
	return result;
}

} // namespace HomeCompa::Flibrary
