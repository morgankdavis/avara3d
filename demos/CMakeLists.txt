
set(INSTALL_DEMOS_ROOT_DIR "${INSTALL_ROOT_DIR}/demos")
set(INSTALL_DEMOS_EXEC_DIR "${INSTALL_DEMOS_ROOT_DIR}")

add_subdirectory(janus)

# dheck the installed demos when CI packages a Windows release.
if (A3D_WINDOWS AND GITLAB_CI_PIPELINE_IID)
	install(CODE "
		if (CMAKE_INSTALL_CONFIG_NAME STREQUAL \"Release\")
			set(DEMO_DIR \"${INSTALL_DEMOS_EXEC_DIR}\")
			include(\"${PROJECT_SOURCE_DIR}/cmake/CheckWindowsDemoRuntime.cmake\")
		endif ()
	")
endif ()
