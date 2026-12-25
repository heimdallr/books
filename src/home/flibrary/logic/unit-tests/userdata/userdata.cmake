AddGTest(logic_userdata
	MOCK
	SOURCE_DIRECTORY
	PROJECT_GROUP UT/App/Logic
	SOURCE_DIRECTORY
		"${CMAKE_CURRENT_LIST_DIR}"
	LINK_LIBRARIES
		Boost::headers
		Qt${QT_MAJOR_VERSION}::Core
		[ QT5 Qt${QT_MAJOR_VERSION}::Widgets ]
	LINK_TARGETS
		logic
		unit-test-util
		util
)
