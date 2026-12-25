#pragma once

#include <set>
#include <unordered_set>

#include <QAbstractItemModel>

#include "fnd/NonCopyMovable.h"

#include "interface/logic/IDataItem.h"

namespace HomeCompa::Flibrary {

class ILibRateProvider;

class BaseModel : public QAbstractItemModel
{
	NON_COPY_MOVABLE(BaseModel)

protected:
	explicit BaseModel(const std::shared_ptr<class IModelProvider>& modelProvider, QObject* parent);
	~BaseModel() override;

protected: // QAbstractItemModel
	QVariant      headerData(int section, Qt::Orientation orientation, int role) const override;
	QVariant      data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
	bool          setData(const QModelIndex& index, const QVariant& value, int role) override;
	bool          removeRows(int row, int count, const QModelIndex& parent) override;
	Qt::ItemFlags flags(const QModelIndex& index) const override;

protected:
	virtual IDataItem* GetInternalPointer(const QModelIndex& index) const;

protected:
	static QVariant GetValue(const IDataItem& item, int column);

private:
	virtual bool Check(const QVariant& value, Qt::CheckState checked) = 0;

private:
	QVariant        GetData(const QModelIndex& index, int role) const;
	static QVariant GetData(int role);
	bool            SetData(const QModelIndex& index, const QVariant& value, int role) const;
	bool            SetData(const QVariant& value, int role);

protected:
	IDataItem::Ptr                          m_data;
	std::shared_ptr<const ILibRateProvider> m_libRateProvider;
	std::optional<int>                      m_checkableColumn;
	int                                     m_columnCount { -1 };
};

} // namespace HomeCompa::Flibrary
