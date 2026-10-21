#pragma once
#include <cmath>
#include <cstdint>

namespace sohcraft {
constexpr double UnitsPerBlock = 40.0;
constexpr double SceneStride = 2048.0;
struct Point { double x, y, z; };
// Rooms share a scene slot. Save files, ages and quest variants do not share builds.
inline std::uint32_t WorldId(unsigned file, unsigned scene, bool adult, bool mq) {
    return ((file & 3u) << 10) | (unsigned(mq) << 9) | (unsigned(adult) << 8) | (scene & 255u);
}
inline Point ToMinecraft(Point p, std::uint32_t world) {
    return {p.x / UnitsPerBlock + (world % 64) * SceneStride, p.y / UnitsPerBlock, p.z / UnitsPerBlock + (world / 64) * SceneStride};
}
inline Point ToZelda(Point p, std::uint32_t world) {
    return {(p.x - (world % 64) * SceneStride) * UnitsPerBlock, p.y * UnitsPerBlock, (p.z - (world / 64) * SceneStride) * UnitsPerBlock};
}
inline float ZeldaYawToMinecraft(std::int16_t yaw) { return -yaw * (360.0f / 65536.0f); }
inline std::int16_t MinecraftYawToZelda(float yaw) { return static_cast<std::int16_t>(std::lround(-yaw * (65536.0f / 360.0f))); }
inline int Region(double value) { return static_cast<int>(std::floor(value / 8.0)); }
inline bool ValidZeldaPosition(Point p) {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z) &&
           std::abs(p.x) < 32700 && std::abs(p.y) < 32700 && std::abs(p.z) < 32700;
}
}
