AddGTest(logic_data
	MOCK
	SOURCE_DIRECTORY
	PROJECT_GROUP UT/App/Logic
	SOURCE_DIRECTORY
		"${CMAKE_CURRENT_LIST_DIR}"
	LINK_LIBRARIES
		Boost::headers
		Qt${QT_MAJOR_VERSION}::Core
	LINK_TARGETS
		flint
		logic
		unit-test-util
		zip
)
