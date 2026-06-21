#include "panel.h"

#include <stdlib.h>

#include <fcntl.h>
#include <time.h>
#include <unistd.h>
#include <sys/statvfs.h>

void meters_sample(panel_t *panel)
{
	char buffer[4096];

	{
		int file = open("/sys/class/hwmon/hwmon1/temp1_input", O_RDONLY);
		read(file, buffer, sizeof(buffer));
		close(file);

		panel->value_target[4] = strtof(buffer, 0) * 0.001;
	}
	{
		int file = open("/sys/class/hwmon/hwmon2/temp1_input", O_RDONLY);
		read(file, buffer, sizeof(buffer));
		close(file);

		panel->value_target[3] = strtof(buffer, 0) * 0.001;
	}
	{
		int file = open("/sys/class/hwmon/hwmon1/device/gpu_busy_percent", O_RDONLY);
		read(file, buffer, sizeof(buffer));
		close(file);

		panel->usage_target[4] = strtof(buffer, 0);
	}
	{
		int file = open("/proc/stat", O_RDONLY);
		read(file, buffer, sizeof(buffer));
		close(file);

		char* str = buffer;
		while (*str != ' ') str++;
		while (*str == ' ') str++;

		uint64_t x[7];

		x[0] = strtoul(str, &str, 0);
		while (*str == ' ') str++;
		x[1] = strtoul(str, &str, 0);
		while (*str == ' ') str++;
		x[2] = strtoul(str, &str, 0);
		while (*str == ' ') str++;
		x[3] = strtoul(str, &str, 0);
		while (*str == ' ') str++;
		x[4] = strtoul(str, &str, 0);
		while (*str == ' ') str++;
		x[5] = strtoul(str, &str, 0);
		while (*str == ' ') str++;
		x[6] = strtoul(str, &str, 0);

		const uint64_t new_total = x[0] + x[1] + x[2] + x[3] + x[4] + x[5] + x[6];
		const uint64_t new_used = x[0] + x[1] + x[2] + x[4] + x[5] + x[6];

		panel->usage_target[3]
			= ((new_used - panel->cpu_used) * 100.0f)
			/ (new_total - panel->cpu_total);

		panel->cpu_used = new_used;
		panel->cpu_total = new_total;
	}
	{
		int file = open("/proc/meminfo", O_RDONLY);
		read(file, buffer, sizeof(buffer));
		close(file);

		char* str = buffer;

		while (*str != ' ') str++;
		while (*str == ' ') str++;
		const uint64_t total = strtoul(str, &str, 0);

		while (*str++ != '\n');
		while (*str++ != '\n');

		while (*str != ' ') str++;
		while (*str == ' ') str++;
		const uint64_t available = strtoul(str, &str, 0);
		const uint64_t used = total - available;

		panel->usage_target[2] = (100.0f * used) / total;
		panel->value_target[2] = used;
	}
	{
		struct statvfs stat = {};
		statvfs("/", &stat);

		uint64_t free_space = stat.f_bsize * stat.f_bavail;
		uint64_t total_space = stat.f_blocks * stat.f_frsize;

		panel->usage_target[1] = (100.0f * (total_space - free_space)) / total_space;
		panel->value_target[1] = free_space / 1024;
	}
	{
		struct statvfs stat = {};
		statvfs("/home", &stat);

		uint64_t free_space = stat.f_bsize * stat.f_bavail;
		uint64_t total_space = stat.f_blocks * stat.f_frsize;

		panel->usage_target[0] = (100.0f * (total_space - free_space)) / total_space;
		panel->value_target[0] = free_space / 1024;
	}
}
