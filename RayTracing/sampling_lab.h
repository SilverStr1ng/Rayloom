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


// W03 Lab A: 1-light vs 2-light PMF check
// Splits one 2x2 light into two adjacent 1x2 lights -> identical geometry, different PMF (1.0 vs 0.5)
inline void run_multi_light_pmf_lab() {
	const point3 x(0, 0, 0);
	const vec3 n_x(0, 1, 0);
	const double rho = 0.6;
	const double f_r = rho / pi;
	const double Le = 10.0;

	// 1-light list: one 2x2 quad (area = 4, pmf = 1.0)
	hittable_list one_light;
	one_light.add(std::make_shared<quad>(
		point3(-1, 4, -1), vec3(2, 0, 0), vec3(0, 0, 2), nullptr
	));

	// 2-light list: two 1x2 quads (each area = 2, pmf = 0.5)
	hittable_list two_lights;
	two_lights.add(std::make_shared<quad>(
		point3(-1, 4, -1), vec3(1, 0, 0), vec3(0, 0, 2), nullptr
	));
	two_lights.add(std::make_shared<quad>(
		point3(0, 4, -1), vec3(1, 0, 0), vec3(0, 0, 2), nullptr
	));

	// 1. Check PDF value for the exact same direction hitting the right half
	vec3 test_dir(0.5, 4.0, 0.0);
	double pdf_1 = one_light.pdf_value(x, test_dir);
	double pdf_2 = two_lights.pdf_value(x, test_dir);

	std::cout << std::fixed << std::setprecision(6);
	std::cout << "=== W03 Multi-Light PMF Check ===\n";
	std::cout << "Same direction (0.5, 4, 0):\n"
		<< "  1-light (area=4, pmf=1.0) pdf_value = " << pdf_1 << "\n"
		<< "  2-light (area=2, pmf=0.5) pdf_value = " << pdf_2 << "\n"
		<< "  abs diff                            = " << std::fabs(pdf_1 - pdf_2) << "\n\n";

	// 2. Compare Monte Carlo direct lighting estimates (N = 100000)
	auto estimate_list = [&](const hittable_list& lights, int N) {
		double sum = 0.0;
		for (int i = 0; i < N; ++i) {
			vec3 d = lights.random(x);
			double cos_x = dot(unit_vector(d), n_x);
			if (cos_x <= 0.0) continue;
			double pdf_val = lights.pdf_value(x, d);
			if (pdf_val > 0.0) {
				sum += (Le * f_r * cos_x) / pdf_val;
			}
		}
		return sum / N;
	};

	const int N = 100000;
	double est_1 = estimate_list(one_light, N);
	double est_2 = estimate_list(two_lights, N);
	std::cout << "Direct lighting estimate (N = " << N << "):\n"
		<< "  1-light estimate = " << est_1 << "\n"
		<< "  2-light estimate = " << est_2 << "\n"
		<< "  abs diff         = " << std::fabs(est_1 - est_2) << "\n\n";
}

// W03 Lab B: Single-path emission counting log (NEE-only rules)
inline color trace_path_with_log(
	const ray& r,
	int depth,
	int max_depth,
	const hittable& world,
	const hittable& lights,
	bool allow_emission
) {
	int bounce = max_depth - depth;
	if (depth <= 0) {
		std::cout << "  [Bounce " << bounce << "] max depth reached -> return (0,0,0)\n";
		return color(0, 0, 0);
	}

	hit_record rec{};
	if (!world.hit(r, interval(0.001, infinity), rec)) {
		std::cout << "  [Bounce " << bounce << "] miss -> background (0,0,0)\n";
		return color(0, 0, 0);
	}

	scatter_record srec{};
	color raw_emit = rec.mat->emitted(r, rec, rec.u, rec.v, rec.p);
	color color_from_emission = allow_emission ? raw_emit : color(0, 0, 0);

	if (!rec.mat->scatter(r, rec, srec)) {
		std::cout << "  [Bounce " << bounce << "] hit LIGHT | allow_emission=" << (allow_emission ? "true" : "false")
			<< " | raw_Le=" << raw_emit.x()
			<< " | counted_Le=" << color_from_emission.x()
			<< (allow_emission ? " (COUNTED)\n" : " (SKIPPED: covered by previous NEE)\n");
		return color_from_emission;
	}

	if (srec.skip_pdf) {
		std::cout << "  [Bounce " << bounce << "] hit DELTA surface | no NEE | next allow_emission=true\n";
		return srec.attenuation * trace_path_with_log(srec.skip_pdf_ray, depth - 1, max_depth, world, lights, true);
	}

	// Non-delta surface: do NEE + continue with cosine_pdf and allow_emission=false
	color color_from_direct(0, 0, 0);
	hittable_pdf light_pdf(lights, rec.p);
	vec3 to_light = light_pdf.generate();
	ray shadow_ray(rec.p, to_light, r.time());
	hit_record light_rec{};
	if (world.hit(shadow_ray, interval(0.001, infinity), light_rec)) {
		color Le = light_rec.mat->emitted(shadow_ray, light_rec, light_rec.u, light_rec.v, light_rec.p);
		double light_pdf_val = light_pdf.value(to_light);
		double scat_pdf = rec.mat->scattering_pdf(r, rec, shadow_ray);
		if (light_pdf_val > 0.0 && scat_pdf > 0.0) {
			color_from_direct = (srec.attenuation * scat_pdf * Le) / light_pdf_val;
		}
	}

	std::cout << "  [Bounce " << bounce << "] hit DIFFUSE surface | NEE_direct=" << color_from_direct.x()
		<< " | next allow_emission=false\n";

	ray scattered(rec.p, srec.pdf_ptr->generate(), r.time());
	double pdf_value = srec.pdf_ptr->value(scattered.direction());
	double scattering_pdf = rec.mat->scattering_pdf(r, rec, scattered);

	color color_from_indirect(0, 0, 0);
	if (pdf_value > 0.0 && scattering_pdf > 0.0) {
		color sample_color = trace_path_with_log(scattered, depth - 1, max_depth, world, lights, false);
		color_from_indirect = (srec.attenuation * scattering_pdf * sample_color) / pdf_value;
	}

	return color_from_emission + color_from_direct + color_from_indirect;
}

inline void run_nee_path_trace_log() {
	auto white = std::make_shared<lambertian>(color(0.7, 0.7, 0.7));
	auto light_mat = std::make_shared<diffuse_light>(color(15, 15, 15));
	auto glass = std::make_shared<dielectric>(1.5);

	auto light_quad = std::make_shared<quad>(
		point3(-1, 4, -1), vec3(2, 0, 0), vec3(0, 0, 2), light_mat
	);

	hittable_list world;
	world.add(std::make_shared<quad>(point3(-5, 0, -5), vec3(10, 0, 0), vec3(0, 0, 10), white)); // floor
	world.add(light_quad);                                                                        // ceiling light
	world.add(std::make_shared<sphere>(point3(0, 1.5, 0), 0.8, glass));                          // glass sphere

	hittable_list lights;
	lights.add(light_quad);

	std::cout << "=== W03 Single-Path Emission Counting Log ===\n";

	std::cout << "Case 1: Camera ray directly hits light\n";
	trace_path_with_log(ray(point3(0, 2, 0), vec3(0, 1, 0)), 5, 5, world, lights, true);

	std::cout << "\nCase 2: Camera ray hits diffuse floor (NEE + indirect with allow_emission=false)\n";
	trace_path_with_log(ray(point3(2, 2, 0), vec3(0, -1, 0)), 5, 5, world, lights, true);

	std::cout << "\nCase 3: Camera ray hits glass sphere (delta -> allow_emission=true)\n";
	trace_path_with_log(ray(point3(0, 1.5, -3), vec3(0, 0, 1)), 5, 5, world, lights, true);
}
