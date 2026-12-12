cmake_minimum_required(VERSION 3.16)

# Headless unit test for klsCollisionChecker. The checker is frontend-independent
# and only borrows the GLfloat type from the GL wrapper, so gl_shim.h is
# force-included to stand in for it -- letting this build and run on a CI runner
# with no OpenGL headers.

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)

include(FetchContent)
if(NOT TARGET doctest::doctest)
	FetchContent_Declare(
		doctest
		GIT_REPOSITORY https://github.com/doctest/doctest.git
		GIT_TAG        v2.4.11
		GIT_SHALLOW    1
	)
	set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
	FetchContent_MakeAvailable(doctest)
endif()

set(_shim "${CMAKE_CURRENT_SOURCE_DIR}/gl_shim.h")

add_executable(test_collision
	"${CMAKE_CURRENT_SOURCE_DIR}/test_collision.cpp"
	"${PROJECT_SOURCE_DIR}/src/gui/klsCollisionChecker.cpp"
)
target_include_directories(test_collision PRIVATE
	"${PROJECT_SOURCE_DIR}/include/gui"
)
target_link_libraries(test_collision PRIVATE doctest::doctest)

# Force-include the GLfloat shim so both the test and klsCollisionChecker.cpp
# compile without the real GL/OS headers.
target_compile_options(test_collision PRIVATE
	"$<$<BOOL:${MSVC}>:/FI${_shim}>"
	"$<$<NOT:$<BOOL:${MSVC}>>:SHELL:-include ${_shim}>"
)

if(ENABLE_SANITIZERS AND NOT MSVC)
	target_compile_options(test_collision PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
	target_link_options(test_collision PRIVATE -fsanitize=address,undefined)
endif()

add_test(NAME collision_tests COMMAND test_collision)

# Typed command serialization (Workstream D). Free of desktop widgets and OpenGL, so
# it just needs the command header and IDType -- no gl_shim.
add_executable(test_cmdserialize
	"${CMAKE_CURRENT_SOURCE_DIR}/test_cmdserialize.cpp"
	"${PROJECT_SOURCE_DIR}/src/gui/command/cmdSerialize.cpp"
)
target_include_directories(test_cmdserialize PRIVATE
	"${PROJECT_SOURCE_DIR}/include/gui/command"
	"${PROJECT_SOURCE_DIR}/logic/include"
)
target_link_libraries(test_cmdserialize PRIVATE doctest::doctest)

if(ENABLE_SANITIZERS AND NOT MSVC)
	target_compile_options(test_cmdserialize PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
	target_link_options(test_cmdserialize PRIVATE -fsanitize=address,undefined)
endif()

add_test(NAME cmdserialize_tests COMMAND test_cmdserialize)

# Keep signal meanings consistent when switching themes on each platform.
add_executable(test_renderstyle "${CMAKE_CURRENT_SOURCE_DIR}/test_renderstyle.cpp")
target_include_directories(test_renderstyle PRIVATE "${PROJECT_SOURCE_DIR}/include/gui")
target_link_libraries(test_renderstyle PRIVATE doctest::doctest)
add_test(NAME renderstyle_tests COMMAND test_renderstyle)

add_executable(test_sidebar_geometry "${CMAKE_CURRENT_SOURCE_DIR}/test_sidebar_geometry.cpp")
target_include_directories(test_sidebar_geometry PRIVATE "${PROJECT_SOURCE_DIR}/include/gui")
target_link_libraries(test_sidebar_geometry PRIVATE doctest::doctest)
add_test(NAME sidebar_geometry_tests COMMAND test_sidebar_geometry)

# XMLParser remains for legacy exports and library files. Its EOF handling must
# stay safe even when it receives non-XML text.
add_executable(test_xmlparser
	"${CMAKE_CURRENT_SOURCE_DIR}/test_xmlparser.cpp"
	"${PROJECT_SOURCE_DIR}/src/gui/XMLParser.cpp"
)
target_include_directories(test_xmlparser PRIVATE
	"${PROJECT_SOURCE_DIR}/include/gui"
)
target_link_libraries(test_xmlparser PRIVATE doctest::doctest)

if(ENABLE_SANITIZERS AND NOT MSVC)
	target_compile_options(test_xmlparser PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
	target_link_options(test_xmlparser PRIVATE -fsanitize=address,undefined)
endif()

add_test(NAME xmlparser_tests COMMAND test_xmlparser)

# Segment-map tidying (issue #110). wireSegment only borrows GLfloat/GLPoint2f
# from the GL wrapper, so the same gl_shim.h the collision test uses is enough.
add_executable(test_segmentmap
	"${CMAKE_CURRENT_SOURCE_DIR}/test_segmentmap.cpp"
	"${PROJECT_SOURCE_DIR}/src/gui/wire/SegmentMap.cpp"
	"${PROJECT_SOURCE_DIR}/src/gui/wireSegment.cpp"
	"${PROJECT_SOURCE_DIR}/src/gui/klsCollisionChecker.cpp"
	"${PROJECT_SOURCE_DIR}/src/gui/gl_defs.cpp"
)
target_include_directories(test_segmentmap PRIVATE
	"${PROJECT_SOURCE_DIR}/include/gui"
	"${PROJECT_SOURCE_DIR}/logic/include"
)
target_link_libraries(test_segmentmap PRIVATE doctest::doctest)
target_compile_options(test_segmentmap PRIVATE
	"$<$<BOOL:${MSVC}>:/FI${_shim}>"
	"$<$<NOT:$<BOOL:${MSVC}>>:SHELL:-include ${_shim}>"
)

if(ENABLE_SANITIZERS AND NOT MSVC)
	target_compile_options(test_segmentmap PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
	target_link_options(test_segmentmap PRIVATE -fsanitize=address,undefined)
endif()

add_test(NAME segmentmap_tests COMMAND test_segmentmap)

# The segment tree's own rules, separated from the wire so they can run with
# no gate, canvas or display. Same GL shim as the segment-map test, and the
# same files wireSegment drags in through its collision base.
add_executable(test_wiretopology
	"${CMAKE_CURRENT_SOURCE_DIR}/test_wiretopology.cpp"
	"${PROJECT_SOURCE_DIR}/src/gui/wire/WireTopology.cpp"
	"${PROJECT_SOURCE_DIR}/src/gui/wire/SegmentMap.cpp"
	"${PROJECT_SOURCE_DIR}/src/gui/wireSegment.cpp"
	"${PROJECT_SOURCE_DIR}/src/gui/klsCollisionChecker.cpp"
	"${PROJECT_SOURCE_DIR}/src/gui/gl_defs.cpp"
)
target_include_directories(test_wiretopology PRIVATE
	"${PROJECT_SOURCE_DIR}/include/gui"
	"${PROJECT_SOURCE_DIR}/logic/include"
)
target_link_libraries(test_wiretopology PRIVATE doctest::doctest)
target_compile_options(test_wiretopology PRIVATE
	"$<$<BOOL:${MSVC}>:/FI${_shim}>"
	"$<$<NOT:$<BOOL:${MSVC}>>:SHELL:-include ${_shim}>"
)

if(ENABLE_SANITIZERS AND NOT MSVC)
	target_compile_options(test_wiretopology PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
	target_link_options(test_wiretopology PRIVATE -fsanitize=address,undefined)
endif()

add_test(NAME wiretopology_tests COMMAND test_wiretopology)

# Dragging a wire's segment, and reattaching a connection after its gate
# moves. Same recipe as the topology test: the code under test sees a shape and
# a table of hotspots, nothing else.
add_executable(test_segmentdrag
	"${CMAKE_CURRENT_SOURCE_DIR}/test_segmentdrag.cpp"
	"${PROJECT_SOURCE_DIR}/src/gui/wire/SegmentDrag.cpp"
	"${PROJECT_SOURCE_DIR}/src/gui/wire/WireTopology.cpp"
	"${PROJECT_SOURCE_DIR}/src/gui/wire/SegmentMap.cpp"
	"${PROJECT_SOURCE_DIR}/src/gui/wireSegment.cpp"
	"${PROJECT_SOURCE_DIR}/src/gui/klsCollisionChecker.cpp"
	"${PROJECT_SOURCE_DIR}/src/gui/gl_defs.cpp"
)
target_include_directories(test_segmentdrag PRIVATE
	"${PROJECT_SOURCE_DIR}/include/gui"
	"${PROJECT_SOURCE_DIR}/logic/include"
)
target_link_libraries(test_segmentdrag PRIVATE doctest::doctest)
target_compile_options(test_segmentdrag PRIVATE
	"$<$<BOOL:${MSVC}>:/FI${_shim}>"
	"$<$<NOT:$<BOOL:${MSVC}>>:SHELL:-include ${_shim}>"
)

if(ENABLE_SANITIZERS AND NOT MSVC)
	target_compile_options(test_segmentdrag PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
	target_link_options(test_segmentdrag PRIVATE -fsanitize=address,undefined)
endif()

add_test(NAME segmentdrag_tests COMMAND test_segmentdrag)
