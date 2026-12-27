AddGTest(logic_model
	MOCK
	SOURCE_DIRECTORY
	PROJECT_GROUP UT/App/Logic
	SOURCE_DIRECTORY
		"${CMAKE_CURRENT_LIST_DIR}"
	SOURCES
		"${CMAKE_CURRENT_LIST_DIR}/../../Collection/CollectionImpl.cpp"
	LINK_LIBRARIES
		Boost::headers
		Qt${QT_MAJOR_VERSION}::Gui
	LINK_TARGETS
		flint
		logging
		logic
		unit-test-util
		util
)
