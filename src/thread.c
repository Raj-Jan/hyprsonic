#include "thread.h"
#include "stb/stb_image.h"

#include <pthread.h>
#include <string.h>
#include <unistd.h>
#include <curl/curl.h>
#include <sys/stat.h>

typedef struct {
	void* data;
	uint64_t size;
} memory_t;

static size_t write_callback(char* contents, size_t size, size_t nmemb, void* userp)
{
	memory_t* mem = userp;
	size_t real_size = size * nmemb;
    size_t new_size = mem->size + real_size + 1;
	uint8_t* ptr = realloc(mem->data, new_size);

	if (!ptr) return 0;

	mem->data = ptr;
	memcpy(mem->data + mem->size, contents, real_size);
	mem->size += real_size;
	return real_size;
}

static void* thread_func(void* arg)
{
	panel_t *panel = arg;

	char* url;
	while (read(panel->thread_read, &url, sizeof(url)) > 0)
	{
		memory_t mem = {};
		mem.data = 0;
		mem.size = 0;

		while (1)
		{
			CURL* curl = curl_easy_init();
			curl_easy_setopt(curl, CURLOPT_URL, url);
			curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
			curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_callback);
			curl_easy_setopt(curl, CURLOPT_WRITEDATA, &mem);

			CURLcode ret = curl_easy_perform(curl);
			curl_easy_cleanup(curl);

			if (ret == CURLE_OK) break;
			
			sleep(10);
		}

		int width, height, channels;
    	uint8_t* image = stbi_load_from_memory(
        	mem.data, mem.size, &width, &height, &channels, STBI_rgb_alpha);
		free(mem.data);

		for (int i = 0; i < width * height; i++)
		{
			uint8_t r = image[i * 4 + 0];
			uint8_t g = image[i * 4 + 1];
			uint8_t b = image[i * 4 + 2];

			image[i * 4 + 0] = b;
			image[i * 4 + 1] = g;
			image[i * 4 + 2] = r;
		}

		const char* name = strrchr(url, '/') + 1;
		panel_conv_cover(panel, name, image, width, height);
		stbi_image_free(image);

		free(url);
	}
	return 0;
}

void create_thread(panel_t *panel)
{
	int fd[2];
	pipe(fd);
	panel->thread_read = fd[0];
	panel->thread_write = fd[1];

	curl_global_init(CURL_GLOBAL_ALL);

	pthread_t thread;
	pthread_create(&thread, 0, thread_func, panel);
	pthread_detach(thread);
}
void handle_thread(panel_t *panel, const char* url)
{
	const char* name = strrchr(url, '/') + 1;

	struct stat sb;
	if (stat(name, &sb) < 0)
	{
		char* str = strdup(url);
		write(panel->thread_write, &str, sizeof(str));
	}
	else
	{
		panel_load_cover(panel, name);
	}
}
