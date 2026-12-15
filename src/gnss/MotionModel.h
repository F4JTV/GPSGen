// Receiver motion for the simulator: a fixed point that can be moved live
// ("go to" at a chosen speed) or a route of waypoints with a speed per
// segment.
//
// The route defines a reference point; the simulated receiver follows it
// through a critically damped second-order filter. Speed and heading changes
// therefore happen with finite acceleration (a few m/s^2), as a real vehicle
// would do, and GPS receivers keep tracking through corners.
#pragma once

#include <vector>

namespace gnss {

struct Waypoint
{
    double latDeg = 0.0;
    double lonDeg = 0.0;
    double altM = 0.0;
    double speedKmh = 50.0; // speed on the segment that starts here
};

class MotionModel
{
public:
    enum class Mode { Static, Route };

    struct State
    {
        double latDeg = 0.0, lonDeg = 0.0, altM = 0.0;
        double speedMs = 0.0;
        double headingDeg = 0.0;
        double distanceDone = 0.0;  // metres along the route / go-to path
        double distanceTotal = 0.0;
        int segment = 0;
        bool moving = false;   // the reference point is advancing
        bool finished = false; // end of route reached (no loop)
        bool paused = false;
    };

    void setStatic(double latDeg, double lonDeg, double altM);
    // Returns false when the route has fewer than two distinct points.
    bool setRoute(const std::vector<Waypoint> &waypoints, bool loop);
    void setLoop(bool loop);
    void setPaused(bool paused) { m_paused = paused; }

    // Static mode: travel from the current reference to the target. A speed
    // of zero or less moves there instantly.
    void goTo(double latDeg, double lonDeg, double altM, double speedKmh);

    Mode mode() const { return m_mode; }

    // Advances by dt seconds; returns the receiver ECEF position.
    void step(double dt, double xyz[3]);
    void position(double xyz[3]) const;
    State state() const;

    // Natural frequency of the follower (rad/s). Lower is smoother.
    void setSmoothing(double omega) { m_omega = omega; }

private:
    struct Seg
    {
        double a[3], b[3];     // ECEF end points
        double altA, altB;
        double length;
        double speed;          // m/s
    };
    void buildSegments(const std::vector<Waypoint> &w, bool closed);
    void referenceAt(double s, double out[3]) const;
    double totalLength() const;

    Mode m_mode = Mode::Static;
    std::vector<Seg> m_segs;   // route or go-to path
    std::vector<Waypoint> m_route;
    bool m_loop = false;
    bool m_paused = false;
    bool m_goToActive = false;
    double m_s = 0.0;          // distance of the reference along m_segs
    int m_seg = 0;

    double m_ref[3] = {0, 0, 0};
    double m_pos[3] = {0, 0, 0};
    double m_vel[3] = {0, 0, 0};
    double m_omega = 0.8;
    bool m_finished = false;
};

} // namespace gnss
