#pragma once

#include "hittable.h"
#include "pdf.h"
#include "material.h"

class camera {
public:
	//  设置宽高比
	double aspect_ratio{ 1.0 };
	int image_width{ 100 };
	int samples_per_pixel{ 10 };
	int max_depth{ 10 };
	color background{};

	double vfov{ 90 };

	point3 lookfrom{ point3(0,0,0) };
	point3 lookat{ point3(0,0,-1) };
	vec3 vup{ vec3(0,1,0) };

	double defocus_angle{ 0 };  // 每个像素光线的变化角度
	double focus_dist{ 10 };    // 从相机lookfrom点到完美对焦平面的距离


	void render(const hittable& world, const hittable& lights) {
		initialize();
		std::cout << "P3\n" << image_width << " " << image_height << "\n255\n";
		for (int j = 0; j < image_height; ++j) {
			std::clog << "\rScanlines remaining: " << (image_height - j) << ' ' << std::flush;
			for (int i = 0; i < image_width; ++i) {
				color pixel_color(0, 0, 0);
				for (int s_j = 0; s_j < sqrt_spp; ++s_j) {
					for (int s_i = 0; s_i < sqrt_spp; ++s_i) {
						ray r = get_ray(i, j, s_i, s_j);
						pixel_color += ray_color(r, max_depth, world, lights);
					}
				}
				write_color(std::cout, pixel_samples_scale * pixel_color);
			}
		}
		std::clog << "\rDone.\n";
	}

private:
	int image_height;
	double pixel_samples_scale;
	int sqrt_spp{};
	double recip_sqrt_spp{};
	point3 center;
	point3 pixel00_loc;
	vec3 pixel_delta_u;
	vec3 pixel_delta_v;
	vec3 u, v, w;
	vec3 defocus_disk_u;
	vec3 defocus_disk_v;


	void initialize() {
		// 计算图像高度，并且确保它至少大于1
		image_height = static_cast<int>(image_width / aspect_ratio);
		image_height = image_height > 1 ? image_height : 1;

		sqrt_spp = int(std::sqrt(samples_per_pixel));

		pixel_samples_scale = 1.0 / (sqrt_spp * sqrt_spp);
		recip_sqrt_spp = 1.0 / sqrt_spp;

		center = lookfrom;


		// 相机配置

		//auto focal_length = (lookfrom - lookat).length();

		auto theta{ degrees_to_radians(vfov) };
		// h = tan(theta/2)是不言自明的
		auto h{ std::tan(theta / 2) };

		// 视口宽度可以小于1，因为他们是实数
		auto viewport_height = 2 * h * focus_dist;
		auto viewport_width = viewport_height * (static_cast<double>(image_width) / static_cast<double>(image_height));

		// 计算相机坐标系的单位正交基
		w = unit_vector(lookfrom - lookat);
		u = unit_vector(cross(vup, w));
		v = cross(w, u);

		// 相机原点
		auto camera_center = point3(0, 0, 0);

		// 计算横跨视口的水平和垂直向量
		auto viewport_u = viewport_width * u;
		auto viewport_v = viewport_height * -v;

		// 计算每个像素对应的变化的delta_x和delta_y
		pixel_delta_u = viewport_u / image_width;
		pixel_delta_v = viewport_v / image_height;

		// 计算左上角坐标的位置
		auto viewport_upper_left = center
			- (focus_dist * w) - viewport_u / 2 - viewport_v / 2;
		pixel00_loc = viewport_upper_left + 0.5 * (pixel_delta_u + pixel_delta_v);

		/**
		*                  y
		*             ↑
		*
		*    (-2,1)         (2,1)
		*       ┌─────────────┐
		*       │             │
		*       │      +      │  ← 视口中心 (0,0,-1)
		*       │             │
		*       └─────────────┘
		*    (-2,-1)        (2,-1)
		*
		*             ↑
		*          camera
		*         (0,0,0)
		*/

		// 计算相机散焦圆盘基向量
		auto defocus_radius{ focus_dist * std::tan(degrees_to_radians(defocus_angle / 2)) };
		defocus_disk_u = u * defocus_radius;
		defocus_disk_v = v * defocus_radius;

	}

	color ray_color(const ray& r, int depth, const hittable& world, const hittable& lights) const {
		if (depth <= 0)
			return color(0, 0, 0);
		hit_record rec;

		// 如果光线没有击中物体，返回背景色
		if (!world.hit(r, interval(0.001, infinity), rec)) {
			return background;
		}

		scatter_record srec{};
		color color_from_emission = rec.mat->emitted(r, rec, rec.u, rec.v, rec.p);
		if (!rec.mat->scatter(r, rec, srec))
			return color_from_emission;

		if (srec.skip_pdf) {
			return srec.attenuation * ray_color(srec.skip_pdf_ray, depth - 1, world, lights);
		}

		auto light_ptr{ std::make_shared<hittable_pdf>(lights, rec.p) };
		mixture_pdf p(light_ptr, srec.pdf_ptr);
		ray scattered{ rec.p, p.generate(), r.time() };
		auto pdf_value{ p.value(scattered.direction()) };


		double scattering_pdf{ rec.mat->scattering_pdf(r,rec,scattered) };

		color sample_color{ ray_color(scattered, depth - 1, world, lights) };
		color color_from_scatter = (srec.attenuation * scattering_pdf * sample_color) / pdf_value;

		return color_from_emission + color_from_scatter;
	}

	ray get_ray(int i, int j, int s_i, int s_j) const {
		// 构造一条源自散焦圆盘并指向像素位置 i, j 周围随机采样点的相机光线。
		auto offset = sample_square_stratified(s_i, s_j);
		auto pixel_sample = pixel00_loc + ((i + offset.x()) * pixel_delta_u) + ((j + offset.y()) * pixel_delta_v);

		auto ray_origin = (defocus_angle < 0) ? center : defocus_disk_sample();
		auto ray_direction = pixel_sample - ray_origin;

		auto ray_time{ random_double() };

		return ray(ray_origin, ray_direction, ray_time);
	}

	vec3 sample_square_stratified(int s_i, int s_j) const {
		// Returns the vector to a random point in the square sub-pixel specified by grid
		// indices s_i and s_j, for an idealized unit square pixel [-.5,-.5] to [+.5,+.5].

		auto px = ((s_i + random_double()) * recip_sqrt_spp) - 0.5;
		auto py = ((s_j + random_double()) * recip_sqrt_spp) - 0.5;

		return vec3(px, py, 0);
	}

	point3 defocus_disk_sample() const {
		auto p{ random_in_unit_disk() };
		return center + (p[0] * defocus_disk_u) + (p[1] * defocus_disk_v);
	}

	vec3 sample_square() const {
		return vec3(random_double() - 0.5, random_double() - 0.5, 0);
	}
};