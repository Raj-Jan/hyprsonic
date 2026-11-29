#include "core.h"
#include "hyprland.h"

#include <string.h>
#include <stdlib.h>
#include <unistd.h>

#include <sys/mman.h>
#include <sys/socket.h>
#include <sys/un.h>

static void hyprland_connect(int fd, const char* path)
{
	struct sockaddr_un addr = { .sun_family = AF_UNIX };

	const char* hypr_sig = getenv("HYPRLAND_INSTANCE_SIGNATURE");
	const char* xdg_dir = getenv("XDG_RUNTIME_DIR");
	
	char* dst = addr.sun_path;
	for (const char* str = xdg_dir; *str; str++) *dst++ = *str;
	for (const char* str = "/hypr/"; *str; str++) *dst++ = *str;
	for (const char* str = hypr_sig; *str; str++) *dst++ = *str;
	for (const char* str = path; *str; str++) *dst++ = *str;

	connect(fd, (struct sockaddr*)&addr, sizeof(addr));
}
static long hyprland_match_app(const char* name)
{
	if (!strncmp(name, "com.microsoft.VSCode", 20)) return 0;
	if (!strncmp(name, "firefox", 7)) return 1;
	if (!strncmp(name, "vesktop", 7)) return 2;
	if (!strncmp(name, "steam", 5)) return 3;
	if (!strncmp(name, "Spotify", 7)) return 4;
	if (!strncmp(name, "blender", 7)) return 5;
	if (!strncmp(name, "krita", 5)) return 6;
	if (!strncmp(name, "osu!", 4)) return 7;

	return 8;
}

static void hyprland_open(
	core_t *core, uint64_t addr, uint32_t index, const char* name)
{
	const uint32_t i = core->hyprland_count;

	if (i >= core->hyprland_limit) return;

	const uint32_t n = hyprland_match_app(name);
	if (n < 8)
	{
		if (!core->hyprland_apps_count[n]++)
		{
			core_set_activ(core, button_apps + n, 1);
		}
	}
	if (!core->hyprland_open_count[index]++)
	{
		core_set_activ(core, button_ws + index, 1);
	}

	core->hyprland_count = i + 1;

	core->hyprland_list[i].addr = addr;
	core->hyprland_list[i].application = n;
	core->hyprland_list[i].workspace = index;
}
static void hyprland_close(
	core_t *core, uint64_t addr)
{
	for (uint32_t i = 0; i < core->hyprland_count; i++)
	{
		if (core->hyprland_list[i].addr == addr)
		{
			uint8_t index = core->hyprland_list[i].workspace;
			uint8_t n = core->hyprland_list[i].application;

			if (n < 8)
			{
				if (!--core->hyprland_apps_count[n])
				{
					core_set_activ(core, button_apps + n, 0);
				}
			}
			if (!--core->hyprland_open_count[index])
			{
				core_set_activ(core, button_ws + index, 0);
			}

			uint32_t j = --core->hyprland_count;
			core->hyprland_list[i] = core->hyprland_list[j];
			return;
		}
	}
}
static void hyprland_move(
	core_t *core, uint64_t addr, uint32_t index_new)
{
	for (uint32_t i = 0; i < core->hyprland_count; i++)
	{
		if (core->hyprland_list[i].addr == addr)
		{
			const long index_old = core->hyprland_list[i].workspace;

			if (!--core->hyprland_open_count[index_old])
			{
				core_set_activ(core, button_ws + index_old, 0);
			}

			core->hyprland_list[i].workspace = index_new;

			if (!core->hyprland_open_count[index_new]++)
			{
				core_set_activ(core, button_ws + index_new, 1);
			}
		}
	}
}

static void hyprland_activeworkspace(core_t *core, char* buf, uint64_t len)
{
    int sock = socket(AF_UNIX, SOCK_STREAM, 0);
    hyprland_connect(sock, "/.socket.sock");

    write(sock, "activeworkspace", 15);
    
    char* str = buf;
    read(sock, buf, len);
    close(sock);

    long i = strtoll(str + 13, 0, 10) - 1;
	if (i >= 0 && i <= 9)
	{
		core->workspace_dst = i;
		core->workspace_pos = 4.5;
	}
}
static void hyprland_clients(core_t *core, char* buf, uint64_t len)
{
	int sock = socket(AF_UNIX, SOCK_STREAM, 0);
	hyprland_connect(sock, "/.socket.sock");

	write(sock, "clients", 7);

	const char* str = buf;
	const char* end = buf + read(sock, buf, len);
	close(sock);

	if (!strncmp(str, "no open windows", 15)) return;

	while (str < end)
	{
		long addr = strtoll(str + 7, 0, 16);
		long index;
		const char* name;

		while (str < end)
		{
			while (*str++ != '\n');
			if (!strncmp(str + 1, "workspace: ", 11))
			{
				index = strtoll(str + 12, 0, 10) - 1;
			}
			if (!strncmp(str, "\tclass: ", 8))
			{
				name = str + sizeof("\tclass: ") - 1;
			}
			if (!strncmp(str, "Window ", 7))
			{
				break;
			}
		}

		hyprland_open(core, addr, index, name);
	}
}

int create_hyprland(core_t *core)
{
    const int fd = socket(AF_UNIX, SOCK_STREAM, 0);

    core->hyprland_list = calloc(128, sizeof(*core->hyprland_list));
    core->hyprland_limit = 128;

	hyprland_connect(fd, "/.socket2.sock");

	const int size = 1ul << 30; // 1 GB
	const int prot = PROT_READ | PROT_WRITE;
	const int flag = MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE;
	char* buf = mmap(0, size, prot, flag, -1, 0);

	hyprland_activeworkspace(core, buf, size);
	hyprland_clients(core, buf, size);

	munmap(buf, size);
	return fd;
}
void handle_hyprland(core_t *core, int fd)
{
	const int size = 1ul << 30; // 1 GB
	const int prot = PROT_READ | PROT_WRITE;
	const int flag = MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE;
	char* buf = mmap(0, size, prot, flag, -1, 0);

	char* ptr = buf;
	char* end = buf + read(fd, buf, size);

	while (ptr < end)
	{
		if (!strncmp(ptr, "workspacev2>>", 13))
		{
			while (*ptr++ != ',');
			const long index = strtoll(ptr, &ptr, 10) - 1;
			if (index >= 0 && index <= 9)
			{
				core->workspace_dst = index;
			}
			continue;
		}
		if (!strncmp(ptr, "openwindow>>", 12))
		{
			while (*ptr++ != '>');
			const long addr = strtoll(ptr + 1, &ptr, 16);
			while (*ptr++ != ',');
			const long index = strtoll(ptr, &ptr, 10) - 1;
			while (*ptr++ != ',');
			const char* app = ptr;

			hyprland_open(core, addr, index, app);
			continue;
		}
		if (!strncmp(ptr, "closewindow>>", 13))
		{
			while (*ptr++ != '>');
			const long addr = strtoll(ptr + 1, &ptr, 16);

			hyprland_close(core, addr);
			continue;
		}
		if (!strncmp(ptr, "movewindowv2>>", 14))
		{
			while (*ptr++ != '>');
			const long addr = strtoll(ptr + 1, &ptr, 16);
			while (*ptr++ != ',');
			while (*ptr++ != ',');
			const long index = strtoll(ptr, &ptr, 10) - 1;

			hyprland_move(core, addr, index);
		}

		while (ptr < end && *ptr++ != '\n');
	}

	munmap(buf, size);
}
void hyprland_move_to(core_t *core, int index)
{
	char msg[] = "dispatch hl.dsp.focus({ workspace = XX })";

	msg[36] = '0' + ((index + 1) / 10);
	msg[37] = '0' + ((index + 1) % 10);

	int sock = socket(AF_UNIX, SOCK_STREAM, 0);
	hyprland_connect(sock, "/.socket.sock");
	write(sock, msg, sizeof(msg) - 1);

	char resp[4];

	read(sock, resp, sizeof(resp));
	close(sock);
}
