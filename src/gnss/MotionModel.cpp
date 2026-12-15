#include "MotionModel.h"

#include "GpsCore.h"

#include <algorithm>
#include <cmath>

namespace gnss {

using gpssim::R2D;

namespace {
void toEcef(double latDeg, double lonDeg, double alt, double xyz[3])
{
    const double llh[3] = {latDeg / R2D, lonDeg / R2D, alt};
    gpssim::llh2xyz(llh, xyz);
}

double dist(const double a[3], const double b[3])
{
    const double d[3] = {b[0] - a[0], b[1] - a[1], b[2] - a[2]};
    return std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
}

constexpr double kMinSpeed = 1.0 / 3.6; // 1 km/h
} // namespace

void MotionModel::setStatic(double latDeg, double lonDeg, double altM)
{
    m_mode = Mode::Static;
    m_segs.clear();
    m_route.clear();
    m_goToActive = false;
    m_finished = false;
    m_paused = false;
    m_s = 0.0;
    m_seg = 0;
    toEcef(latDeg, lonDeg, altM, m_ref);
    std::copy(m_ref, m_ref + 3, m_pos);
    std::fill(m_vel, m_vel + 3, 0.0);
}

void MotionModel::buildSegments(const std::vector<Waypoint> &w, bool closed)
{
    m_segs.clear();
    const size_t n = w.size();
    const size_t count = closed ? n : n - 1;
    for (size_t i = 0; i < count; ++i) {
        const Waypoint &p = w[i];
        const Waypoint &q = w[(i + 1) % n];
        Seg s;
        toEcef(p.latDeg, p.lonDeg, p.altM, s.a);
        toEcef(q.latDeg, q.lonDeg, q.altM, s.b);
        s.altA = p.altM;
        s.altB = q.altM;
        s.length = dist(s.a, s.b);
        s.speed = std::max(p.speedKmh / 3.6, kMinSpeed);
        if (s.length > 0.01)
            m_segs.push_back(s);
    }
}

bool MotionModel::setRoute(const std::vector<Waypoint> &waypoints, bool loop)
{
    if (waypoints.size() < 2)
        return false;
    m_route = waypoints;
    m_loop = loop;
    buildSegments(m_route, loop);
    if (m_segs.empty())
        return false;
    m_mode = Mode::Route;
    m_goToActive = false;
    m_finished = false;
    m_paused = false;
    m_s = 0.0;
    m_seg = 0;
    referenceAt(0.0, m_ref);
    std::copy(m_ref, m_ref + 3, m_pos);
    std::fill(m_vel, m_vel + 3, 0.0);
    return true;
}

void MotionModel::setLoop(bool loop)
{
    if (m_mode != Mode::Route || loop == m_loop) {
        m_loop = loop;
        return;
    }
    m_loop = loop;
    const double s = m_s;
    buildSegments(m_route, loop);
    m_s = std::min(s, totalLength());
    if (loop)
        m_finished = false;
}

void MotionModel::goTo(double latDeg, double lonDeg, double altM, double speedKmh)
{
    if (m_mode != Mode::Static)
        return;
    double target[3];
    toEcef(latDeg, lonDeg, altM, target);
    if (speedKmh <= 0.0) {
        // Instant jump: receivers will lose lock and re-acquire.
        std::copy(target, target + 3, m_ref);
        std::copy(target, target + 3, m_pos);
        std::fill(m_vel, m_vel + 3, 0.0);
        m_segs.clear();
        m_goToActive = false;
        return;
    }
    double llh[3];
    gpssim::xyz2llh(m_ref, llh);
    Seg s;
    std::copy(m_ref, m_ref + 3, s.a);
    std::copy(target, target + 3, s.b);
    s.altA = llh[2];
    s.altB = altM;
    s.length = dist(s.a, s.b);
    s.speed = std::max(speedKmh / 3.6, kMinSpeed);
    m_segs.clear();
    if (s.length > 0.01)
        m_segs.push_back(s);
    m_s = 0.0;
    m_seg = 0;
    m_goToActive = !m_segs.empty();
}

double MotionModel::totalLength() const
{
    double l = 0.0;
    for (const Seg &s : m_segs)
        l += s.length;
    return l;
}

void MotionModel::referenceAt(double s, double out[3]) const
{
    double acc = 0.0;
    for (size_t i = 0; i < m_segs.size(); ++i) {
        const Seg &g = m_segs[i];
        if (s <= acc + g.length || i + 1 == m_segs.size()) {
            const double f = g.length > 0 ? std::clamp((s - acc) / g.length, 0.0, 1.0) : 0.0;
            double p[3] = {g.a[0] + f * (g.b[0] - g.a[0]), g.a[1] + f * (g.b[1] - g.a[1]),
                           g.a[2] + f * (g.b[2] - g.a[2])};
            // Back onto the ellipsoid at the interpolated altitude: a straight
            // chord would dip below the surface on long segments.
            double llh[3];
            gpssim::xyz2llh(p, llh);
            llh[2] = g.altA + f * (g.altB - g.altA);
            gpssim::llh2xyz(llh, out);
            return;
        }
        acc += g.length;
    }
    std::copy(m_ref, m_ref + 3, out);
}

void MotionModel::step(double dt, double xyz[3])
{
    // 1. Advance the reference point along the path.
    const bool pathActive = (m_mode == Mode::Route) || m_goToActive;
    if (pathActive && !m_paused && !m_segs.empty() && !m_finished) {
        double remaining = dt;
        while (remaining > 1e-9) {
            const double total = totalLength();
            if (m_s >= total - 1e-9) {
                if (m_mode == Mode::Route && m_loop && total > 0.0) {
                    m_s -= total;
                    if (m_s < 0.0)
                        m_s = 0.0;
                    continue;
                }
                m_s = total;
                m_finished = (m_mode == Mode::Route);
                m_goToActive = false;
                break;
            }
            double acc = 0.0;
            int idx = 0;
            for (; idx < static_cast<int>(m_segs.size()) - 1; ++idx) {
                if (m_s < acc + m_segs[idx].length)
                    break;
                acc += m_segs[idx].length;
            }
            m_seg = idx;
            const Seg &g = m_segs[idx];
            const double toEnd = acc + g.length - m_s;
            const double ds = g.speed * remaining;
            if (ds < toEnd) {
                m_s += ds;
                remaining = 0.0;
            } else {
                m_s = acc + g.length;
                remaining -= toEnd / g.speed;
            }
        }
        referenceAt(m_s, m_ref);
    }

    // 2. Critically damped follower: x'' = w^2 (r - x) - 2 w x'
    const int sub = 10;
    const double h = dt / sub;
    const double w = m_omega;
    for (int k = 0; k < sub; ++k) {
        for (int i = 0; i < 3; ++i) {
            const double a = w * w * (m_ref[i] - m_pos[i]) - 2.0 * w * m_vel[i];
            m_vel[i] += a * h;
            m_pos[i] += m_vel[i] * h;
        }
    }
    position(xyz);
}

void MotionModel::position(double xyz[3]) const
{
    std::copy(m_pos, m_pos + 3, xyz);
}

MotionModel::State MotionModel::state() const
{
    State st;
    double llh[3];
    gpssim::xyz2llh(m_pos, llh);
    st.latDeg = llh[0] * R2D;
    st.lonDeg = llh[1] * R2D;
    st.altM = llh[2];
    st.speedMs = std::sqrt(m_vel[0] * m_vel[0] + m_vel[1] * m_vel[1] + m_vel[2] * m_vel[2]);
    // Heading from the local north/east velocity components
    double t[3][3], neu[3];
    gpssim::ltcmat(llh, t);
    double v[3] = {m_vel[0], m_vel[1], m_vel[2]};
    gpssim::ecef2neu(v, t, neu);
    double hdg = std::atan2(neu[1], neu[0]) * R2D;
    if (hdg < 0)
        hdg += 360.0;
    st.headingDeg = st.speedMs > 0.2 ? hdg : 0.0;
    st.distanceDone = m_s;
    st.distanceTotal = totalLength();
    st.segment = m_seg;
    st.moving = ((m_mode == Mode::Route) || m_goToActive) && !m_paused && !m_finished;
    st.finished = m_finished;
    st.paused = m_paused;
    return st;
}

} // namespace gnss
