#pragma once

namespace drivesight {

// One Euro filter: a low-pass filter with a cutoff that rises with speed.
// Slow hand tremor is reduced, while fast head movements stay responsive.
class OneEuroFilter {
public:
    OneEuroFilter(double minCutoffHz = 1.5, double beta = 0.01, double derivativeCutoffHz = 1.0);

    void configure(double minCutoffHz, double beta, double derivativeCutoffHz = 1.0);
    void reset();
    void reset(double value);

    double filter(double value, double dtSeconds);
    bool initialized() const { return initialized_; }

private:
    static double smoothingFactor(double cutoffHz, double dtSeconds);

    double minCutoffHz_ = 1.5;
    double beta_ = 0.01;
    double derivativeCutoffHz_ = 1.0;
    bool initialized_ = false;
    double previousRaw_ = 0.0;
    double filteredDerivative_ = 0.0;
    double filteredValue_ = 0.0;
};

}  // namespace drivesight
