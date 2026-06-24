#include "hyprland.h"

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
	if (!strncmp(name, "code", 4)) return 0;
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
	hyprland_t *hyprland, panel_t *panel, uint64_t addr, uint32_t index, const char* name)
{
	const uint32_t i = hyprland->window_count;

	if (i >= hyprland->window_limit) return;

	const uint32_t n = hyprland_match_app(name);
	if (n < 8)
	{
		if (!hyprland->application_count[n]++)
		{
			panel_set_activ(panel, panel_button_apps + n, 1);
		}
	}
	if (!hyprland->workspace_count[index]++)
	{
		panel_set_activ(panel, panel_button_ws + index, 1);
	}

	hyprland->window_count = i + 1;

	hyprland->window_pool[i].addr = addr;
	hyprland->window_pool[i].application = n;
	hyprland->window_pool[i].workspace = index;
}
static void hyprland_close(
	hyprland_t *hyprland, panel_t *panel, uint64_t addr)
{
	for (uint32_t i = 0; i < hyprland->window_count; i++)
	{
		if (hyprland->window_pool[i].addr == addr)
		{
			uint8_t index = hyprland->window_pool[i].workspace;
			uint8_t n = hyprland->window_pool[i].application;

			if (n < 8)
			{
				if (!--hyprland->application_count[n])
				{
					panel_set_activ(panel, panel_button_apps + n, 0);
				}
			}
			if (!--hyprland->workspace_count[index])
			{
				panel_set_activ(panel, panel_button_ws + index, 0);
			}

			uint32_t j = --hyprland->window_count;
			hyprland->window_pool[i] = hyprland->window_pool[j];
			return;
		}
	}
}
static void hyprland_move(
	hyprland_t *hyprland, panel_t *panel, uint64_t addr, uint32_t index_new)
{
	for (uint32_t i = 0; i < hyprland->window_count; i++)
	{
		if (hyprland->window_pool[i].addr == addr)
		{
			const long index_old = hyprland->window_pool[i].workspace;

			if (!--hyprland->workspace_count[index_old])
			{
				panel_set_activ(panel, panel_button_ws + index_old, 0);
			}

			hyprland->window_pool[i].workspace = index_new;

			if (!hyprland->workspace_count[index_new]++)
			{
				panel_set_activ(panel, panel_button_ws + index_new, 1);
			}
		}
	}
}

static void hyprland_activeworkspace(
	hyprland_t *hyprland, panel_t *panel, char* buf, uint64_t buf_len)
{
	int sock = socket(AF_UNIX, SOCK_STREAM, 0);
	hyprland_connect(sock, "/.socket.sock");

	write(sock, "activeworkspace", 15);
	
	char* str = buf;
	read(sock, buf, buf_len);
	close(sock);

	long i = strtoll(str + 13, 0, 10) - 1;

	panel->workspace_dst = i;
	panel->workspace_pos = i;
}
static void hyprland_clients(
	hyprland_t *hyprland, panel_t *panel, char* buf, uint64_t buf_len)
{
	int sock = socket(AF_UNIX, SOCK_STREAM, 0);
	hyprland_connect(sock, "/.socket.sock");

	write(sock, "clients", 7);

	const char* str = buf;
	const char* end = buf + read(sock, buf, buf_len);
	close(sock);

	if (!strncmp(str, "no open windows", 15))
	{
		return;
	}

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

		hyprland_open(hyprland, panel, addr, index, name);
	}
}

int create_hyprland(hyprland_t **dest, panel_t *panel)
{
	const int fd = socket(AF_UNIX, SOCK_STREAM, 0);
	const int size = 64 << 10; // 64 KB -> 4091 windows
	const int prot = PROT_READ | PROT_WRITE;
	const int flag = MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE;
	hyprland_t *hyprland = mmap(0, size, prot, flag, -1, 0);

	*dest = hyprland;
	
	const int limit = (size - sizeof(*hyprland)) / sizeof(*hyprland->window_pool);

	hyprland->window_count = 0;
	hyprland->window_limit = limit;

	for (int i = 0; i < 10; i++)
	{
		hyprland->workspace_count[i] = 0;
	}

	char* buf = malloc(size);

	hyprland_connect(fd, "/.socket2.sock");
	hyprland_activeworkspace(hyprland, panel, buf, size);
	hyprland_clients(hyprland, panel, buf, size);

	free(buf);
	return fd;
}
void handle_hyprland(hyprland_t *hyprland, panel_t *panel, int fd)
{
	char buffer[4096];

	char* ptr = buffer;
	char* end = buffer + read(fd, buffer, sizeof(buffer));

	while (ptr < end)
	{
		if (!strncmp(ptr, "workspacev2>>", 13))
		{
			while (*ptr++ != ',');
			const long index = strtoll(ptr, &ptr, 10) - 1;

			panel->workspace_dst = index;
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

			hyprland_open(hyprland, panel, addr, index, app);
			continue;
		}
		if (!strncmp(ptr, "closewindow>>", 13))
		{
			while (*ptr++ != '>');
			const long addr = strtoll(ptr + 1, &ptr, 16);

			hyprland_close(hyprland, panel, addr);
			continue;
		}
		if (!strncmp(ptr, "movewindowv2>>", 14))
		{
			while (*ptr++ != '>');
			const long addr = strtoll(ptr + 1, &ptr, 16);
			while (*ptr++ != ',');
			while (*ptr++ != ',');
			const long index = strtoll(ptr, &ptr, 10) - 1;

			hyprland_move(hyprland, panel, addr, index);
		}

		while (ptr < end && *ptr++ != '\n');
	}
}

void hyprland_move_to(uint32_t index)
{
	char msg[] = "dispatch hl.dsp.focus({ workspace =  XX })";

	msg[37] = '0' + ((index + 1) / 10);
	msg[38] = '0' + ((index + 1) % 10);

	int sock = socket(AF_UNIX, SOCK_STREAM, 0);
	hyprland_connect(sock, "/.socket.sock");
	write(sock, msg, sizeof(msg));

	char resp[4];

	read(sock, resp, sizeof(resp));
	close(sock);
}
