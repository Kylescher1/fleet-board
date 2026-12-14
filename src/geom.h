// Fleet Board: plan-view geometry. Same convention as Steady Loader's core: x is LEFT, z is forward at heading 0,
// headings and articulation angles are positive to the left. The game's steer input is positive to the right.
#pragma once
#include <cmath>
#include <algorithm>
namespace fb {
constexpr double PI = 3.14159265358979323846, DEG = PI / 180;
inline double Cl(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
inline double Wrap(double a) { while (a > PI) a -= 2 * PI; while (a < -PI) a += 2 * PI; return a; }
struct V2 { double x = 0, z = 0; };
inline V2 Dir(double h) { return {std::sin(h), std::cos(h)}; }
inline V2 Left(double h) { return {std::cos(h), -std::sin(h)}; }
inline V2 operator+(V2 a, V2 b) { return {a.x + b.x, a.z + b.z}; }
inline V2 operator-(V2 a, V2 b) { return {a.x - b.x, a.z - b.z}; }
inline V2 operator*(V2 a, double k) { return {a.x * k, a.z * k}; }
inline double Dot(V2 a, V2 b) { return a.x * b.x + a.z * b.z; }
inline double LenSq(V2 a) { return a.x * a.x + a.z * a.z; }
inline double DistSq(V2 a, V2 b) { return LenSq(a - b); }
inline double Len(V2 a) { return std::sqrt(a.x * a.x + a.z * a.z); }
inline double Dist(V2 a, V2 b) { return Len(a - b); }
inline double HeadingOf(V2 d) { return std::atan2(d.x, d.z); }   // Dir(HeadingOf(d)) == d / |d|
// closest point on segment ab to p: t in [0,1]
inline double SegT(V2 a, V2 b, V2 p) { V2 d = b - a; double l2 = Dot(d, d); return l2 < 1e-9 ? 0 : Cl(Dot(p - a, d) / l2, 0, 1); }
}  // namespace fb
