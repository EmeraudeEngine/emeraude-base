if ( NOT TARGET_BINARY_FOR_SETUP )
	message(FATAL_ERROR "TARGET_BINARY_FOR_SETUP is not SET !")
endif ()

message("Enabling FastGLTF library ...")

if ( MSVC )
	target_link_libraries(${TARGET_BINARY_FOR_SETUP} PRIVATE
		debug "${EMERAUDE_EXT_LIBS_PATH}/lib/fastgltf.lib"
		optimized "${EMERAUDE_EXT_LIBS_PATH}/lib/fastgltf.lib"
	)
else ()
	target_link_libraries(${TARGET_BINARY_FOR_SETUP} PRIVATE "${EMERAUDE_EXT_LIBS_PATH}/lib/libfastgltf.a")
endif ()

# ⚠️ The macOS ext-deps archives build fastgltf with FASTGLTF_DISABLE_CUSTOM_MEMORY_POOL (recipe
# libraries/fastgltf.yaml of ext-deps-generator): its pool is a std::pmr::monotonic_buffer_resource, Apple's libc++
# exports std::pmr from macOS 14.0 only, and the loader refuses a binary importing it (docs/caution-points.md
# § Build / Compiler, "std::pmr on macOS before 14.0"). The define changes the layout of fastgltf::Parser and of the
# Asset containers, so every file including a fastgltf header must see the archive's value. The archive's
# fastgltfConfig.cmake exports it, but this file links the raw library: it is repeated here, and must follow the
# recipe. PRIVATE: only the consumer's .cpp files include fastgltf.
if ( APPLE )
	target_compile_definitions(${TARGET_BINARY_FOR_SETUP} PRIVATE FASTGLTF_DISABLE_CUSTOM_MEMORY_POOL=1)
endif ()
