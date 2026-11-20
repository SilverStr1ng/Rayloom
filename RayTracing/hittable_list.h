#pragma once

#include "aabb.h"
#include "hittable.h"

#include <memory>
#include <vector>
#include <utility>

class hittable_list : public hittable {
public:
	std::vector<std::shared_ptr<hittable>> objects{};

	hittable_list() = default;
	explicit hittable_list(std::shared_ptr<hittable> object) {
		add(std::move(object));
	}

	void clear() {
		objects.clear();
	}

	void add(std::shared_ptr<hittable> object) {
		bbox = aabb(bbox, object->bounding_box());
		objects.push_back(std::move(object));
	}

	bool hit(const ray& r, interval r_t, hit_record& rec) const override {
		hit_record temp_rec{};
		bool hit_anything{ false };

		auto closest_so_far{ r_t.max };

		for (const auto& object : objects) {
			if (object->hit(r, interval(r_t.min, closest_so_far), temp_rec)) {
				hit_anything = true;
				closest_so_far = temp_rec.t;
				rec = temp_rec;
			}
		}

		return hit_anything;
	}

	aabb bounding_box() const override {
		return bbox;
	}

	double pdf_value(const point3& origin, const vec3& direction) const override {
		auto weight{ 1.0 / objects.size() };
		auto sum{ 0.0 };

		for (const auto& object : objects) {
			sum += weight * object->pdf_value(origin, direction);
		}

		return sum;
	}

	vec3 random(const point3& origin) const override {
		auto int_size{ static_cast<int>(objects.size()) };
		return objects[random_int(0, int_size - 1)]->random(origin);
	}

private:
	aabb bbox;
};