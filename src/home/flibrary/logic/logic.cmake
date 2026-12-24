AddTarget(logic	shared_lib
	PROJECT_GROUP App
	SOURCE_DIRECTORY
		"${CMAKE_CURRENT_LIST_DIR}"
	EXCLUDE_SOURCES
		${CMAKE_CURRENT_LIST_DIR}/unit-tests
		${CMAKE_CURRENT_LIST_DIR}/unit-tests-app
	LINK_LIBRARIES
		Boost::headers
		plog::plog
		ZLIB::ZLIB
		Qt${QT_MAJOR_VERSION}::Gui
		Qt${QT_MAJOR_VERSION}::Network
		[ QT5 Qt${QT_MAJOR_VERSION}::Widgets ]
	LINK_TARGETS
		dbfactory
		flidjvu
		flint
		flipdf
		fnd
		genre
		inpx
		joke
		logging
		network
		platform
		rest
		util
		ver
		zip
)

AddGTest(logic
	MOCK
	PROJECT_GROUP UT/App
	SOURCE_DIRECTORY
		"${CMAKE_CURRENT_LIST_DIR}/unit-tests"
	SOURCES
		"${CMAKE_CURRENT_LIST_DIR}/Collection/CollectionImpl.cpp"
	LINK_LIBRARIES
		Boost::headers
		Qt${QT_MAJOR_VERSION}::Widgets
		Qt${QT_MAJOR_VERSION}::Network
	LINK_TARGETS
		flint
		fnd
		logic
		logging
		util
		unit-test-util
		ver
		zip
	DEPENDENCIES
		ut_test_app
)

AddGTest(test_app
	MOCK
	PROJECT_GROUP UT/App
	SOURCE_DIRECTORY
		"${CMAKE_CURRENT_LIST_DIR}/unit-tests-app"
	LINK_LIBRARIES
		Boost::headers
		Qt${QT_MAJOR_VERSION}::Core
		[ QT5 Qt${QT_MAJOR_VERSION}::Widgets ]
	LINK_TARGETS
		logic
)
