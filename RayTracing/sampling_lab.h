#pragma once

#include "pdf.h"
#include "quad.h"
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

	std::shared_ptr<pdf> p0 = std::make_shared<cosine_pdf>(vec3(0, 0, 1));
	std::shared_ptr<pdf> p1 = std::make_shared<sphere_pdf>();

	mixture_pdf mixture_sampler_1(p0, p1, 0.25);
	mixture_pdf mixture_sampler_2(p0, p1, 0.50);
	mixture_pdf mixture_sampler_3(p0, p1, 0.75);

	std::cout << std::fixed << std::setprecision(6);
	std::cout << "=== Fixed Point Mixture Lab (rho = " << rho
		<< ", Truth = " << ground_truth << ") ===\n";

	// Print p1, p2, and p_mix for one sample direction
	vec3 test_dir = unit_vector(vec3(1, 0, 1));
	double v1 = p0->value(test_dir);
	double v2 = p1->value(test_dir);
	std::cout << "Test dir = (0.707107, 0, 0.707107): p1(cos) = " << v1
		<< ", p2(sph) = " << v2 << "\n"
		<< "  alpha=0.25 -> p_mix = " << mixture_sampler_1.value(test_dir)
		<< " (expected " << (0.25 * v1 + 0.75 * v2) << ")\n"
		<< "  alpha=0.50 -> p_mix = " << mixture_sampler_2.value(test_dir)
		<< " (expected " << (0.50 * v1 + 0.50 * v2) << ")\n"
		<< "  alpha=0.75 -> p_mix = " << mixture_sampler_3.value(test_dir)
		<< " (expected " << (0.75 * v1 + 0.25 * v2) << ")\n\n";

	std::cout << "  N        |  alpha=0.25 (err)      |  alpha=0.50 (err)      |  alpha=0.75 (err)\n";
	std::cout << "-----------+------------------------+------------------------+------------------------\n";

	for (int N : {1000, 10000, 100000}) {
		double mix_1 = estimate_fixed_point(mixture_sampler_1, rho, N);
		double mix_2 = estimate_fixed_point(mixture_sampler_2, rho, N);
		double mix_3 = estimate_fixed_point(mixture_sampler_3, rho, N);

		std::cout << std::setw(10) << N << " | "
			<< mix_1 << " (" << std::showpos << (mix_1 - ground_truth) << std::noshowpos << ") | "
			<< mix_2 << " (" << std::showpos << (mix_2 - ground_truth) << std::noshowpos << ") | "
			<< mix_3 << " (" << std::showpos << (mix_3 - ground_truth) << std::noshowpos << ")\n";
	}
}

inline void run_quad_area_solid_angle() {
	point3 origin(0, 0, 0); // 观察点
	vec3 n_x(0, 1, 0); // y轴上的单位向量（地面法线）

	// 矩形
	point3 Q(-1, 4, -1);
	vec3 u(2, 0, 0);
	vec3 v(0, 0, 2);

	quad light_quad(Q, u, v, nullptr);

	double area{ cross(u,v).length() };

	vec3 d{ light_quad.random(origin) };  // 指向灯面上随机一点q的向量 (q-origin)
	vec3 d3{ 3.0 * d };

	auto inspect = [&](const char* label, const vec3& dir) {
		ray r(origin, dir);
		hit_record rec{};
		if (!light_quad.hit(r, interval(0.001, infinity), rec)) {
			std::cout << label << ": missed!\n";
			return;
		}
		double d_len_sq{ dir.length_squared() };

		// t相同距离沿着向量移动了多少倍
		// 距离q-O = td
		// 有 r² = t² * d ²
		double r2{ rec.t * rec.t * d_len_sq };
		double cos_L{ std::fabs(dot(dir,rec.normal) / dir.length()) };
		double pdf_omega{ light_quad.pdf_value(origin, dir) };

		std::cout << "[" << label << "]\n"
			<< "  hit point rec.p = " << rec.p << " (r.at(t) = " << r.at(rec.t) << ")\n"
			<< "  t               = " << rec.t << "\n"
			<< "  |d|^2           = " << d_len_sq << "\n"
			<< "  r^2 = t^2*|d|^2 = " << r2 << "\n"
			<< "  |cos_L|         = " << cos_L << "\n"
			<< "  area            = " << area << "\n"
			<< "  pdf_omega       = " << pdf_omega << "\n\n";
		};

	std::cout << std::fixed << std::setprecision(6);
	inspect("d", d);
	inspect("3*d", d3);

	/**
	* 针对同一个光源采样点q
	* 方位角的数学形式为 (fr * Le * cos_theta)/p_Omega(omega) <-> (fr * Le * cos_x) pdf_omega
	* 面积形式为 (fr * Le * cos_theta_x * (abs(cos_theta_L) / r^2))/P_A_q <-> (f_r * le * cos_x * (cos_L/r2)) / p_A
	*/

	const double rho{ 0.6 };
	const double f_r{ rho / pi };
	const double Le{ 10.0 };

	hit_record rec{};
	if (light_quad.hit(ray(origin, d), interval(0.001, infinity), rec)) {
		double r2{ rec.t * rec.t * d.length_squared() };
		double cos_L{ std::fabs(dot(d, rec.normal) / d.length()) };
		double cos_x{ std::fmax(0.0, dot(unit_vector(d),n_x)) };

		double pdf_omega{ light_quad.pdf_value(origin, d) };
		double p_A{ 1.0 / area };

		double contrib_omega{ (f_r * Le * cos_x) / pdf_omega };
		double contrib_area{ (f_r * Le * cos_x * (cos_L / r2)) / p_A };

		std::cout << "[Contribution Comparison]\n"
			<< "  solid-angle form = " << contrib_omega << "\n"
			<< "  area form        = " << contrib_area << "\n"
			<< "  abs diff         = " << std::fabs(contrib_omega - contrib_area) << "\n";
	
	}

}


// Single-point Next Event Estimation (NEE) for one emissive quad:
// - Samples points on light_quad, checks visibility against world in t in (0.001, 0.999)
// - Occluded samples contribute 0 and are still counted in N (PDF is unchanged)
inline double sample_direct_light(
	const point3& x,
	const vec3& n_x,
	double rho,
	const quad& light_quad,
	double Le,
	const hittable& world,
	int N
) {
	const double f_r = rho / pi;
	double sum = 0.0;

	for (int i = 0; i < N; ++i) {
		// 1. Sample a point q on the light -> d = q - x
		vec3 d = light_quad.random(x);
		double cos_x = dot(unit_vector(d), n_x);
		if (cos_x <= 0.0) {
			continue; // Below the shading hemisphere -> contributes 0
		}

		// 2. Shadow ray visibility test: t=0 is x, t=1 is q on the light
		hit_record shadow_rec{};
		if (world.hit(ray(x, d), interval(0.001, 0.999), shadow_rec)) {
			continue; // Occluded -> contributes 0, still counted in N
		}

		// 3. Evaluate solid-angle PDF (unaffected by occlusion) and accumulate
		double pdf_omega = light_quad.pdf_value(x, d);
		if (pdf_omega > 0.0) {
			sum += (Le * f_r * cos_x) / pdf_omega;
		}
	}

	return sum / N;
}

inline void run_single_point_nee_lab() {
	const point3 x(0, 0, 0);
	const vec3 n_x(0, 1, 0);
	const double rho = 0.6;
	const double Le = 10.0;

	auto light_ptr = std::make_shared<quad>(
		point3(-1, 4, -1), vec3(2, 0, 0), vec3(0, 0, 2), nullptr
	);

	// Case 1: Unoccluded (only the light itself in world)
	hittable_list world_open;
	world_open.add(light_ptr);

	// Case 2: Half occluded (blocker at y=2 covering x >= 0)
	hittable_list world_half;
	world_half.add(light_ptr);
	world_half.add(std::make_shared<quad>(
		point3(0, 2, -2), vec3(2, 0, 0), vec3(0, 0, 4), nullptr
	));

	// Case 3: Fully occluded (blocker at y=2 covering the entire light)
	hittable_list world_full;
	world_full.add(light_ptr);
	world_full.add(std::make_shared<quad>(
		point3(-2, 2, -2), vec3(4, 0, 0), vec3(0, 0, 4), nullptr
	));

	std::cout << std::fixed << std::setprecision(6);
	std::cout << "=== Single-Point NEE Lab (rho = " << rho << ", Le = " << Le << ") ===\n";
	std::cout << "  N        |  Unoccluded   |  Half-Occluded |  Fully-Occluded\n";
	std::cout << "-----------+---------------+----------------+-----------------\n";

	for (int N : {10000, 100000}) {
		double est_open = sample_direct_light(x, n_x, rho, *light_ptr, Le, world_open, N);
		double est_half = sample_direct_light(x, n_x, rho, *light_ptr, Le, world_half, N);
		double est_full = sample_direct_light(x, n_x, rho, *light_ptr, Le, world_full, N);

		std::cout << std::setw(10) << N << " | "
			<< std::setw(13) << est_open << " | "
			<< std::setw(14) << est_half << " | "
			<< std::setw(15) << est_full << "\n";
	}
}
