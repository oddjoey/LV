#pragma once

// Lordi's precompiled header: the big, rarely changing third-party and standard headers, parsed
// once instead of in every file. LV.vcxproj force-includes it into the engine's own sources, so no
// source names it and builds without it (CMake, a game's own project) are unaffected.
//
// Only put headers here that almost never change. The configuration defines below have to match
// the ones in Utility.h, Graphics.h and Texture.h, which still define them for builds without it.

#ifndef NOMINMAX
#define NOMINMAX
#endif

// Utility.h
#define GLM_FORCE_RADIANS
#define GLM_FORCE_DEPTH_ZERO_TO_ONE

// Graphics.h
#ifdef _WIN32
#define VK_USE_PLATFORM_WIN32_KHR
#endif
#define GLFW_INCLUDE_VULKAN
#define VULKAN_HPP_NO_CONSTRUCTORS
#define VULKAN_HPP_DISPATCH_LOADER_DYNAMIC 1

// Standard library
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <deque>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <iostream>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <type_traits>
#include <unordered_map>
#include <vector>

// Third party
#include <GLFW/glfw3.h>
#ifdef _WIN32
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#endif

#include <vulkan/vulkan.hpp>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <termcolor.hpp>

#include <magic_enum.hpp>

#include <imgui.h>
