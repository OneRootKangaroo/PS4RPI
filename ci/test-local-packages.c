#include "../RPI/local_packages.h"

#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

struct results {
	int count;
	int root_package;
	int nested_package;
};

static bool collect(const struct local_package_info* info, void* opaque) {
	struct results* results = opaque;
	++results->count;
	if (strcmp(info->name, "root.pkg") == 0) {
		++results->root_package;
		assert(info->size == 4);
	}
	if (strcmp(info->name, "nested.PKG") == 0) {
		++results->nested_package;
		assert(info->size == 7);
	}
	return true;
}

static void write_file(const char* path, const char* data) {
	int fd = open(path, O_CREAT | O_WRONLY | O_TRUNC, 0600);
	assert(fd >= 0);
	assert(write(fd, data, strlen(data)) == (ssize_t)strlen(data));
	close(fd);
}

int main(void) {
	assert(local_package_path_valid("/mnt/usb0/game.pkg"));
	assert(local_package_path_valid("/mnt/usb1/folder/My Game.PKG"));
	assert(!local_package_path_valid("/mnt/usb0/"));
	assert(!local_package_path_valid("/mnt/usb2/game.pkg"));
	assert(!local_package_path_valid("/user/app/game.pkg"));
	assert(!local_package_path_valid("/mnt/usb0/../secret.pkg"));
	assert(!local_package_path_valid("/mnt/usb0/./game.pkg"));
	assert(!local_package_path_valid("/mnt/usb0//game.pkg"));
	assert(!local_package_path_valid("/mnt/usb0/game.txt"));
	assert(!local_package_path_valid("/mnt/usb0/.pkg"));
	assert(!local_package_path_valid("/mnt/usb0/bad\nname.pkg"));
	assert(local_package_open("/mnt/usb0/not-present.pkg") < 0);

	char root[] = "/tmp/rpi-local-packages.XXXXXX";
	assert(mkdtemp(root));
	char nested[256], path[256], missing[256];
	snprintf(nested, sizeof(nested), "%s/games", root);
	assert(mkdir(nested, 0700) == 0);
	snprintf(path, sizeof(path), "%s/root.pkg", root);
	write_file(path, "data");
	snprintf(path, sizeof(path), "%s/games/nested.PKG", root);
	write_file(path, "content");
	snprintf(path, sizeof(path), "%s/ignore.txt", root);
	write_file(path, "ignored");
	snprintf(path, sizeof(path), "%s/link.pkg", root);
	assert(symlink("/etc/passwd", path) == 0);
	snprintf(missing, sizeof(missing), "%s/not-mounted", root);

	const char* roots[] = { root, missing, root };
	struct results results = {0};
	bool truncated = true;
	assert(local_packages_scan(roots, 3, collect, &results, &truncated));
	assert(results.count == 4); /* A repeated root is scanned twice. */
	assert(results.root_package == 2);
	assert(results.nested_package == 2);
	assert(!truncated);

	snprintf(path, sizeof(path), "%s/link.pkg", root);
	unlink(path);
	snprintf(path, sizeof(path), "%s/ignore.txt", root);
	unlink(path);
	snprintf(path, sizeof(path), "%s/root.pkg", root);
	unlink(path);
	snprintf(path, sizeof(path), "%s/games/nested.PKG", root);
	unlink(path);
	rmdir(nested);
	rmdir(root);
	puts("USB package validation and scanning passed");
	return 0;
}
