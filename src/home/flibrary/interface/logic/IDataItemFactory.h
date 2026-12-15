#pragma once

#include "interface/logic/IDataItem.h"

namespace HomeCompa::Flibrary {

class IDataItemFactory // NOLINT(cppcoreguidelines-special-member-functions)
{
public:
	virtual ~IDataItemFactory() = default;
#define DATA_ITEM(NAME) virtual IDataItem::Ptr Create##NAME(IDataItem *parent = nullptr) const = 0;
	DATA_ITEMS_X_MACRO
#undef DATA_ITEM

	template <typename T>
	IDataItem::Ptr Create(IDataItem* parent = nullptr) = delete;

	virtual int BookItemRemapColumn(int column) const = 0;
};

#define DATA_ITEM(NAME) template <> inline IDataItem::Ptr IDataItemFactory::Create<NAME>(IDataItem* parent) { return Create##NAME(parent); }
DATA_ITEMS_X_MACRO
#undef DATA_ITEM

} // namespace HomeCompa::Flibrary
