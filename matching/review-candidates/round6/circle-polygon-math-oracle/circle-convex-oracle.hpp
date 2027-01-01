// A new independent geometric oracle. This is NOT an AVS ABI or historical
// implementation. Contract: closed circle and ordered vertices of a filled,
// nonzero-area convex quadrilateral (an adjacent duplicate is permitted),
// ordinary finite geometry and nonnegative radius.
#pragma once
#include <array>
#include <algorithm>
struct GeometryPoint { double x, y; };
inline double squared(double x) { return x*x; }
inline bool circleIntersectsFilledConvexFour(GeometryPoint c, double radius,
                                             const std::array<GeometryPoint,4>& vertices) {
    bool positive=false, negative=false;
    for (unsigned i=0;i<vertices.size();++i) {
        const auto a=vertices[i], b=vertices[(i+1)%vertices.size()];
        const double cross=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
        positive=positive || cross>0.;
        negative=negative || cross<0.;
    }
    if (!(positive&&negative)) return true; // center inside or on polygon
    const double radius2=squared(radius);
    for (unsigned i=0;i<vertices.size();++i) {
        const auto a=vertices[i], b=vertices[(i+1)%vertices.size()];
        const double dx=b.x-a.x,dy=b.y-a.y;
        const double length2=squared(dx)+squared(dy);
        const double ax=c.x-a.x,ay=c.y-a.y;
        const double along=ax*dx+ay*dy;
        if (length2==0. || along<=0.) {
            if (squared(ax)+squared(ay)<=radius2) return true;
        } else if (along>=length2) {
            if (squared(c.x-b.x)+squared(c.y-b.y)<=radius2) return true;
        } else {
            const double cross=dx*ay-dy*ax;
            // Squared point-to-line distance compared without division.
            if (squared(cross)<=radius2*length2) return true;
        }
    }
    return false;
}
