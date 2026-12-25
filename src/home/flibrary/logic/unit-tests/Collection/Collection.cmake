AddGTest(logic_collection
	MOCK
	SOURCE_DIRECTORY
	PROJECT_GROUP UT/App/Logic
	SOURCE_DIRECTORY
		"${CMAKE_CURRENT_LIST_DIR}"
	SOURCES
		"${CMAKE_CURRENT_LIST_DIR}/../../Collection/CollectionImpl.cpp"
	LINK_LIBRARIES
		Boost::headers
		Qt${QT_MAJOR_VERSION}::Core
		[ QT5 Qt${QT_MAJOR_VERSION}::Widgets ]
	LINK_TARGETS
		flint
		fnd
		logic
		logging		
		unit-test-util
		util
)
