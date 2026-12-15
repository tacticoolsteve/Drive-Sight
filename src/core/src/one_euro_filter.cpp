#include "drivesight/core/one_euro_filter.hpp"

#include "drivesight/core/types.hpp"

#include <cmath>

namespace drivesight {

namespace {
constexpr double kTwoPi = 2.0 * kPi;
constexpr double kMinDtSeconds = 1.0 / 240.0;
constexpr double kMaxDtSeconds = 0.5;
}

OneEuroFilter::OneEuroFilter(double minCutoffHz, double beta, double derivativeCutoffHz)
    : minCutoffHz_(minCutoffHz), beta_(beta), derivativeCutoffHz_(derivativeCutoffHz) {}

void OneEuroFilter::configure(double minCutoffHz, double beta, double derivativeCutoffHz) {
    minCutoffHz_ = minCutoffHz > 0.001 ? minCutoffHz : 0.001;
    beta_ = beta >= 0.0 ? beta : 0.0;
    derivativeCutoffHz_ = derivativeCutoffHz > 0.001 ? derivativeCutoffHz : 0.001;
}

void OneEuroFilter::reset() {
    initialized_ = false;
    previousRaw_ = 0.0;
    filteredDerivative_ = 0.0;
    filteredValue_ = 0.0;
}

void OneEuroFilter::reset(double value) {
    initialized_ = true;
    previousRaw_ = value;
    filteredDerivative_ = 0.0;
    filteredValue_ = value;
}

double OneEuroFilter::smoothingFactor(double cutoffHz, double dtSeconds) {
    const double cutoff = cutoffHz > 0.001 ? cutoffHz : 0.001;
    const double tau = 1.0 / (kTwoPi * cutoff);
    return 1.0 / (1.0 + tau / dtSeconds);
}

double OneEuroFilter::filter(double value, double dtSeconds) {
    if (!std::isfinite(value)) {
        return initialized_ ? filteredValue_ : 0.0;
    }
    if (!initialized_) {
        reset(value);
        return filteredValue_;
    }

    if (!std::isfinite(dtSeconds)) {
        dtSeconds = kMinDtSeconds;
    }
    dtSeconds = clampValue(dtSeconds, kMinDtSeconds, kMaxDtSeconds);

    const double derivative = (value - previousRaw_) / dtSeconds;
    previousRaw_ = value;
    const double derivativeAlpha = smoothingFactor(derivativeCutoffHz_, dtSeconds);
    filteredDerivative_ = derivativeAlpha * derivative +
                          (1.0 - derivativeAlpha) * filteredDerivative_;

    const double cutoff = minCutoffHz_ + beta_ * std::abs(filteredDerivative_);
    const double alpha = smoothingFactor(cutoff, dtSeconds);
    filteredValue_ = alpha * value + (1.0 - alpha) * filteredValue_;
    return filteredValue_;
}

}  // namespace drivesight
