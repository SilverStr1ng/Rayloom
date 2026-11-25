#pragma once

#include "pdf.h"
#include "rtweekend.h"

#include <cmath>
#include <iomanip>
#include <iostream>

// Fixed surface point experiment:
// - Normal n = (0, 0, 1)
// - Lambertian albedo rho (BRDF f_r = rho / pi)
// - Incident radiance: Li = 1 + z for upper hemisphere (z > 0), 0 for lower hemisphere (z <= 0)
// - Analytical ground truth: I = 5 * rho / 3
inline double estimate_fixed_point(const pdf& sampler, double rho, int N) {
    double sum = 0.0;

    for (int i = 0; i < N; ++i) {
        // 1. Sample a direction from the proposal PDF and normalize it
        vec3 w = unit_vector(sampler.generate());
        double z = w.z(); // cos(theta) = dot(w, n) = z since n = (0, 0, 1)

        // 2. Lower hemisphere contributes 0 (still counted in total sample count N)
        if (z <= 0.0) {
            continue;
        }

        // 3. Numerator (integrand): f_r * cos(theta) * Li
        double Li = 1.0 + z;
        double integrand = (rho / pi) * z * Li;

        // 4. Denominator (proposal solid-angle PDF at direction w)
        double pdf_val = sampler.value(w);
        if (pdf_val > 0.0) {
            sum += integrand / pdf_val;
        }
    }

    // 5. Average over all N samples
    return sum / N;
}

inline void run_sampler_comparison() {
    const double rho = 0.6; // Ground truth 5 * rho / 3 == 1.0
    const double ground_truth = 5.0 * rho / 3.0;

    cosine_pdf cos_sampler(vec3(0, 0, 1));
    sphere_pdf sph_sampler;

    std::cout << std::fixed << std::setprecision(6);
    std::cout << "=== Fixed Point Sampling Lab (rho = " << rho
              << ", Truth = " << ground_truth << ") ===\n";
    std::cout << "  N        |  cosine_pdf (err)      |  sphere_pdf (err)\n";
    std::cout << "-----------+------------------------+------------------------\n";

    for (int N : {1000, 10000, 100000}) {
        double est_cos = estimate_fixed_point(cos_sampler, rho, N);
        double est_sph = estimate_fixed_point(sph_sampler, rho, N);

        std::cout << std::setw(10) << N << " | "
                  << est_cos << " (" << std::showpos << (est_cos - ground_truth) << std::noshowpos << ") | "
                  << est_sph << " (" << std::showpos << (est_sph - ground_truth) << std::noshowpos << ")\n";
    }
}
