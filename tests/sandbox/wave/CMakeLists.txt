# Stage only the models this sandbox uses. Keep a single source copy in rigidbody.
set(model_dir "${CMAKE_CURRENT_SOURCE_DIR}/../rigidbody/data/models")
set(data_dir "${CMAKE_CURRENT_BINARY_DIR}/data")
foreach (model rubber_duck apple_lod orange_lod banana_lod pear_lod pineapple_lod)
	file(GLOB_RECURSE files CONFIGURE_DEPENDS RELATIVE "${model_dir}" "${model_dir}/${model}/*")
	foreach (file IN LISTS files)
		configure_file("${model_dir}/${file}" "${data_dir}/models/${file}" COPYONLY)
	endforeach ()
endforeach ()

a3d_add_sandbox(
		SOURCES
		App.cc
		App.h
		Wave.cc
		Wave.h
		main.cc

		DATA_DIRECTORY
		"${data_dir}"

		DATA_DESTINATION
		"/tests/data")

if (CMAKE_CONFIGURATION_TYPES AND NOT A3D_WEB)
	add_custom_command(TARGET a3d-sandbox-wave POST_BUILD
			COMMAND ${CMAKE_COMMAND} -E copy_directory
			"${data_dir}" "$<TARGET_FILE_DIR:a3d-sandbox-wave>/data"
			VERBATIM)
endif ()
