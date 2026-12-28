cmake_minimum_required(VERSION 3.15)
project(DOM CXX)

set(ORBITER_SDK "" CACHE PATH "Ruta a la carpeta Orbitersdk del SDK de Orbiter 2024")
set(ORBITER_DIR "" CACHE PATH "Ruta a la carpeta raiz de Orbiter 2024 (contiene Modules/)")

add_library(DOM SHARED DOM.cpp DOM.h DOM.def)
target_include_directories(DOM PRIVATE ${ORBITER_SDK}/include)
target_link_directories(DOM PRIVATE ${ORBITER_SDK}/lib)
target_link_libraries(DOM PRIVATE Orbiter Orbitersdk)
set_target_properties(DOM PROPERTIES
	OUTPUT_NAME "DOM"
	RUNTIME_OUTPUT_DIRECTORY_RELEASE "${ORBITER_DIR}/Modules"
	RUNTIME_OUTPUT_DIRECTORY_DEBUG "${ORBITER_DIR}/Modules")
