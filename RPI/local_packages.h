#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define LOCAL_PACKAGE_PATH_MAX 480

struct local_package_info {
	char path[LOCAL_PACKAGE_PATH_MAX + 1];
	char name[256];
	uint64_t size;
};

typedef bool local_package_callback(const struct local_package_info* info, void* opaque);

/* Only regular .pkg files below the PS4's two USB mount points are accepted. */
bool local_package_path_valid(const char* path);
int local_package_open(const char* path);

/* Scan roots recursively with fixed depth and result limits. Missing USB mounts
   are treated as empty; truncated is set when the result limit is reached. */
bool local_packages_scan(const char* const* roots, size_t root_count,
	local_package_callback callback, void* opaque, bool* truncated);
