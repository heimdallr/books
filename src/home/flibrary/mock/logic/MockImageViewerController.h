#pragma once

#include <QImage>

#include <gmock/gmock.h>

#include "interface/logic/IImageViewerController.h"

namespace HomeCompa::Flibrary::Test {

class MockImageViewerControllerObserver : public IImageViewerController::IObserver
{
public: // IImageViewerController::IObserver
	MOCK_METHOD(void, OnCountChanges, (int count), (override));
	MOCK_METHOD(void, OnImageReceived, (QImage pixmap, const QString& description), (override));
};

class MockImageViewerController : public IImageViewerController
{
public: // IImageViewerController
	MOCK_METHOD(QAbstractItemModel*, GetImageModel, (), (noexcept, override));
	MOCK_METHOD(void, SetImageSize, (int value), (override));
	MOCK_METHOD(void, PrepareImage, (const QModelIndex&), (override));
	MOCK_METHOD(void, RequestImage, (const QModelIndex&), (override));
	MOCK_METHOD(void, Filter, (QString filter), (override));
	MOCK_METHOD(void, Save, (const QString& folder, const QList<QModelIndex>& indices), (override));
	MOCK_METHOD(void, RegisterObserver, (IObserver * observer), (override));
	MOCK_METHOD(void, UnregisterObserver, (IObserver * observer), (override));
};

static_assert(!std::is_abstract_v<MockImageViewerControllerObserver>, "MockImageViewerControllerObserver is abstract!");
static_assert(!std::is_abstract_v<MockImageViewerController>, "MockImageViewerController is abstract!");

} // namespace HomeCompa::Flibrary::Test
