#include "local_packages.h"

#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

#define LOCAL_PACKAGE_SCAN_DEPTH 4
#define LOCAL_PACKAGE_SCAN_LIMIT 128

static const char* const s_usb_roots[] = {
	"/mnt/usb0",
	"/mnt/usb1",
};

static const char* usb_relative_path(const char* path) {
	size_t i;

	if (!path || strlen(path) > LOCAL_PACKAGE_PATH_MAX) {
		return NULL;
	}
	for (i = 0; i < sizeof(s_usb_roots) / sizeof(s_usb_roots[0]); ++i) {
		size_t length = strlen(s_usb_roots[i]);
		if (strncmp(path, s_usb_roots[i], length) == 0 && path[length] == '/' && path[length + 1] != '\0') {
			return path + length + 1;
		}
	}
	return NULL;
}

static bool package_name_valid(const char* name) {
	size_t length = strlen(name);
	return length > 4 && length <= 255 && strcasecmp(name + length - 4, ".pkg") == 0;
}

bool local_package_path_valid(const char* path) {
	const char* relative = usb_relative_path(path);
	const char* component;
	const char* p;
	const char* name;
	size_t name_length;

	if (!relative) {
		return false;
	}
	component = relative;
	for (p = relative;; ++p) {
		if (*p == '/' || *p == '\0') {
			size_t length = (size_t)(p - component);
			if (length == 0 || length > 255 ||
				(length == 1 && component[0] == '.') ||
				(length == 2 && component[0] == '.' && component[1] == '.')) {
				return false;
			}
			if (*p == '\0') {
				name = component;
				name_length = length;
				break;
			}
			component = p + 1;
		} else if ((unsigned char)*p < 0x20 || *p == 0x7f) {
			return false;
		}
	}
	return name_length > 4 && strcasecmp(name + name_length - 4, ".pkg") == 0;
}

int local_package_open(const char* path) {
	struct stat info;
	int fd;

	if (!local_package_path_valid(path)) {
		return -1;
	}
	fd = open(path, O_RDONLY | O_NOFOLLOW);
	if (fd < 0) {
		return -1;
	}
	if (fstat(fd, &info) != 0 || !S_ISREG(info.st_mode)) {
		close(fd);
		return -1;
	}
	return fd;
}

struct scan_context {
	local_package_callback* callback;
	void* opaque;
	size_t count;
	bool ok;
	bool truncated;
};

static void scan_directory(const char* path, unsigned int depth, struct scan_context* context) {
	DIR* directory;
	struct dirent* entry;

	if (context->truncated || !context->ok) {
		return;
	}
	directory = opendir(path);
	if (!directory) {
		return;
	}
	while (!context->truncated && context->ok && (entry = readdir(directory)) != NULL) {
		char child[LOCAL_PACKAGE_PATH_MAX + 1];
		struct stat info;
		int length;

		if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
			continue;
		}
		length = snprintf(child, sizeof(child), "%s/%s", path, entry->d_name);
		if (length < 0 || length > LOCAL_PACKAGE_PATH_MAX) {
			continue;
		}
		if (lstat(child, &info) != 0) {
			continue;
		}
		if (S_ISDIR(info.st_mode)) {
			if (depth < LOCAL_PACKAGE_SCAN_DEPTH) {
				scan_directory(child, depth + 1, context);
			}
			continue;
		}
		if (!S_ISREG(info.st_mode) || !package_name_valid(entry->d_name)) {
			continue;
		}
		if (context->count >= LOCAL_PACKAGE_SCAN_LIMIT) {
			context->truncated = true;
			break;
		}

		struct local_package_info package;
		memset(&package, 0, sizeof(package));
		strlcpy(package.path, child, sizeof(package.path));
		strlcpy(package.name, entry->d_name, sizeof(package.name));
		package.size = (uint64_t)info.st_size;
		++context->count;
		context->ok = context->callback(&package, context->opaque);
	}
	closedir(directory);
}

bool local_packages_scan(const char* const* roots, size_t root_count,
	local_package_callback callback, void* opaque, bool* truncated) {
	struct scan_context context;
	size_t i;

	if (!roots || !callback) {
		return false;
	}
	memset(&context, 0, sizeof(context));
	context.callback = callback;
	context.opaque = opaque;
	context.ok = true;
	for (i = 0; i < root_count && !context.truncated && context.ok; ++i) {
		scan_directory(roots[i], 0, &context);
	}
	if (truncated) {
		*truncated = context.truncated;
	}
	return context.ok;
}
