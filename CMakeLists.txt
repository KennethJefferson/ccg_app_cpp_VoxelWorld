cmake_minimum_required(VERSION 3.20)
project(VulkanVoxelWorld LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Vulkan REQUIRED)
find_package(glfw3 CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)

file(GLOB_RECURSE SRC CONFIGURE_DEPENDS src/*.cpp src/*.hpp)
add_executable(VulkanVoxelWorld ${SRC})

target_link_libraries(VulkanVoxelWorld PRIVATE Vulkan::Vulkan glfw glm::glm)
target_compile_definitions(VulkanVoxelWorld PRIVATE GLFW_INCLUDE_NONE)

if (MSVC)
  target_compile_options(VulkanVoxelWorld PRIVATE /W4)
else()
  target_compile_options(VulkanVoxelWorld PRIVATE -Wall -Wextra -Wpedantic)
endif()

find_program(GLSLC glslc HINTS "$ENV{VULKAN_SDK}/Bin")
if (GLSLC)
  file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/shaders)
  foreach(SHADER voxel.vert voxel.frag)
    add_custom_command(
      OUTPUT ${CMAKE_BINARY_DIR}/shaders/${SHADER}.spv
      COMMAND ${GLSLC} ${CMAKE_SOURCE_DIR}/shaders/${SHADER} -o ${CMAKE_BINARY_DIR}/shaders/${SHADER}.spv
      DEPENDS ${CMAKE_SOURCE_DIR}/shaders/${SHADER}
      VERBATIM)
    list(APPEND SPV ${CMAKE_BINARY_DIR}/shaders/${SHADER}.spv)
  endforeach()
  add_custom_target(Shaders DEPENDS ${SPV})
  add_dependencies(VulkanVoxelWorld Shaders)
endif()