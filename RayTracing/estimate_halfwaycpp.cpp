#include "rtweekend.h"

#include <algorithm>
#include <vector>
#include <iostream>
#include <iomanip>

struct sample {
	double x;
	double p_x;
};

bool compare_by_x(const sample& a, const sample& b) {
	return a.x < b.x;
}

int main() {
	const unsigned int N = 1000000;
	sample samples[N];
	double sum{ 0.0 };


	for (unsigned i{ 0 }; i < N; i++) {
		auto x{ random_double(0,2 * pi) };
		auto sinx{ std::sin(x) };
		auto p_x{ exp(-x / 2 * pi) * sinx * sinx };

		sum += p_x;

		sample this_sample = { x,p_x };

		samples[i] = this_sample;

	}

	std::sort(std::begin(samples), std::end(samples), compare_by_x);
	
}