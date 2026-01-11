#define _POSIX_C_SOURCE 200809L
#include <errno.h>
#include <getopt.h>
#include <signal.h>
#include <spawn.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <wayland-client.h>
#include <wayland-server-core.h>

#include "wlr-output-management-unstable-v1-client-protocol.h"

extern char **environ;

struct output_head {
	struct wl_list link;
	struct zwlr_output_head_v1 *head;
	char *name;
	bool enabled;
	bool finished;
};

struct state {
	struct wl_display *display;
	struct wl_event_loop *event_loop;
	struct wl_event_source *display_event_source;
	struct zwlr_output_manager_v1 *output_manager;
	struct wl_list heads;
	struct wl_event_source *sleep_timer;
	const char *sleep_cmd;
	const char *internal_display;
	int timeout_ms;
	bool running;
	bool ready;
};

static void usage(void) {
	fprintf(stderr, "usage: yasumi [-i <output>] [-t <timeout>] [-s <sleep-cmd>]\n");
	fprintf(stderr, "  -i <output>  Internal display name (default: eDP-1)\n");
	fprintf(stderr, "  -t <ms>      Timeout in milliseconds (default: 5000)\n");
	fprintf(stderr, "  -s <cmd>     Command to run for sleep (default: systemctl suspend)\n");
}

static void do_sleep(struct state *state) {
	pid_t pid;
	char *argv[] = {"sh", "-c", (char *)state->sleep_cmd, NULL};

	posix_spawnattr_t attr;
	posix_spawnattr_init(&attr);

	sigset_t sigdefault;
	sigemptyset(&sigdefault);
	sigaddset(&sigdefault, SIGCHLD);
	posix_spawnattr_setsigdefault(&attr, &sigdefault);
	posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSIGDEF);

	int ret = posix_spawn(&pid, "/bin/sh", NULL, &attr, argv, environ);
	posix_spawnattr_destroy(&attr);
	if (ret != 0) {
		fprintf(stderr, "failed to spawn sleep command: %s\n", strerror(ret));
	}
}

static int sleep_timer_callback(void *data) {
	struct state *state = data;
	fprintf(stderr, "oyasuminasai\n");
	do_sleep(state);
	state->sleep_timer = NULL;
	return 0;
}

static void evaluate_sleep_conditions(struct state *state) {
	bool only_internal = true;
	bool internal_disabled = false;
	bool internal_exists = false;

	struct output_head *head;
	wl_list_for_each(head, &state->heads, link) {
		if (head->name == NULL) {
			continue;
		}
		if (strcmp(head->name, state->internal_display) == 0) {
			internal_exists = true;
			internal_disabled = !head->enabled;
		} else {
			only_internal = false;
		}
	}

	if (!state->ready && internal_exists && (!only_internal || !internal_disabled)) {
		state->ready = true;
		fprintf(stderr, "yasumi ready\n");
	}

	if (state->ready && only_internal && internal_exists && internal_disabled) {
		if (state->sleep_timer == NULL) {
			state->sleep_timer = wl_event_loop_add_timer(
				state->event_loop, sleep_timer_callback, state);
		}
		wl_event_source_timer_update(state->sleep_timer, state->timeout_ms);
		return;
	} else if (state->sleep_timer != NULL) {
		wl_event_source_remove(state->sleep_timer);
		state->sleep_timer = NULL;
	}
}

static void head_handle_name(void *data, struct zwlr_output_head_v1 *wlr_head,
		const char *name) {
	(void)wlr_head;
	struct output_head *head = data;
	free(head->name);
	head->name = strdup(name);
}

static void head_handle_description(void *data,
		struct zwlr_output_head_v1 *wlr_head, const char *description) {
	(void)data; (void)wlr_head; (void)description;
}

static void head_handle_physical_size(void *data,
		struct zwlr_output_head_v1 *wlr_head, int32_t width, int32_t height) {
	(void)data; (void)wlr_head; (void)width; (void)height;
}

static void head_handle_mode(void *data, struct zwlr_output_head_v1 *wlr_head,
		struct zwlr_output_mode_v1 *mode) {
	(void)data; (void)wlr_head; (void)mode;
}

static void head_handle_enabled(void *data,
		struct zwlr_output_head_v1 *wlr_head, int32_t enabled) {
	(void)wlr_head;
	struct output_head *head = data;
	head->enabled = enabled;
}

static void head_handle_current_mode(void *data,
		struct zwlr_output_head_v1 *wlr_head,
		struct zwlr_output_mode_v1 *mode) {
	(void)data; (void)wlr_head; (void)mode;
}

static void head_handle_position(void *data,
		struct zwlr_output_head_v1 *wlr_head, int32_t x, int32_t y) {
	(void)data; (void)wlr_head; (void)x; (void)y;
}

static void head_handle_transform(void *data,
		struct zwlr_output_head_v1 *wlr_head, int32_t transform) {
	(void)data; (void)wlr_head; (void)transform;
}

static void head_handle_scale(void *data, struct zwlr_output_head_v1 *wlr_head,
		wl_fixed_t scale) {
	(void)data; (void)wlr_head; (void)scale;
}

static void head_handle_finished(void *data,
		struct zwlr_output_head_v1 *wlr_head) {
	(void)wlr_head;
	struct output_head *head = data;
	head->finished = true;
}

static void head_handle_make(void *data, struct zwlr_output_head_v1 *wlr_head,
		const char *make) {
	(void)data; (void)wlr_head; (void)make;
}

static void head_handle_model(void *data, struct zwlr_output_head_v1 *wlr_head,
		const char *model) {
	(void)data; (void)wlr_head; (void)model;
}

static void head_handle_serial_number(void *data,
		struct zwlr_output_head_v1 *wlr_head, const char *serial_number) {
	(void)data; (void)wlr_head; (void)serial_number;
}

static void head_handle_adaptive_sync(void *data,
		struct zwlr_output_head_v1 *wlr_head, uint32_t state) {
	(void)data; (void)wlr_head; (void)state;
}

static const struct zwlr_output_head_v1_listener head_listener = {
	.name = head_handle_name,
	.description = head_handle_description,
	.physical_size = head_handle_physical_size,
	.mode = head_handle_mode,
	.enabled = head_handle_enabled,
	.current_mode = head_handle_current_mode,
	.position = head_handle_position,
	.transform = head_handle_transform,
	.scale = head_handle_scale,
	.finished = head_handle_finished,
	.make = head_handle_make,
	.model = head_handle_model,
	.serial_number = head_handle_serial_number,
	.adaptive_sync = head_handle_adaptive_sync,
};

static void output_manager_handle_head(void *data,
		struct zwlr_output_manager_v1 *manager,
		struct zwlr_output_head_v1 *wlr_head) {
	(void)manager;
	struct state *state = data;

	struct output_head *head = calloc(1, sizeof(*head));
	if (head == NULL) {
		fprintf(stderr, "failed to allocate output head\n");
		return;
	}

	head->head = wlr_head;
	head->enabled = false;
	head->finished = false;
	wl_list_insert(&state->heads, &head->link);

	zwlr_output_head_v1_add_listener(wlr_head, &head_listener, head);
}

static void output_manager_handle_done(void *data,
		struct zwlr_output_manager_v1 *manager, uint32_t serial) {
	(void)manager; (void)serial;
	struct state *state = data;

	// Remove finished heads
	struct output_head *head, *tmp;
	wl_list_for_each_safe(head, tmp, &state->heads, link) {
		if (head->finished) {
			wl_list_remove(&head->link);
			zwlr_output_head_v1_destroy(head->head);
			free(head->name);
			free(head);
		}
	}

	evaluate_sleep_conditions(state);
}

static void output_manager_handle_finished(void *data,
		struct zwlr_output_manager_v1 *manager) {
	(void)manager;
	struct state *state = data;
	state->running = false;
}

static const struct zwlr_output_manager_v1_listener output_manager_listener = {
	.head = output_manager_handle_head,
	.done = output_manager_handle_done,
	.finished = output_manager_handle_finished,
};

static void registry_handle_global(void *data, struct wl_registry *registry,
		uint32_t name, const char *interface, uint32_t version) {
	struct state *state = data;

	if (strcmp(interface, zwlr_output_manager_v1_interface.name) == 0) {
		uint32_t bind_version = version < 4 ? version : 4;
		state->output_manager = wl_registry_bind(registry, name,
			&zwlr_output_manager_v1_interface, bind_version);
		zwlr_output_manager_v1_add_listener(state->output_manager,
			&output_manager_listener, state);
	}
}

static void registry_handle_global_remove(void *data,
		struct wl_registry *registry, uint32_t name) {
	(void)data; (void)registry; (void)name;
}

static const struct wl_registry_listener registry_listener = {
	.global = registry_handle_global,
	.global_remove = registry_handle_global_remove,
};

static int display_event(int fd, uint32_t mask, void *data) {
	(void)fd;
	struct state *state = data;

	if (mask & WL_EVENT_HANGUP) {
		state->running = false;
		return 0;
	}

	if (mask & WL_EVENT_ERROR) {
		state->running = false;
		return 0;
	}

	if (mask & WL_EVENT_READABLE) {
		if (wl_display_dispatch(state->display) == -1) {
			state->running = false;
		}
	}

	if (mask & WL_EVENT_WRITABLE) {
		wl_display_flush(state->display);
	}

	return 0;
}

static int handle_signal(int sig, void *data) {
	(void)sig;
	struct state *state = data;
	state->running = false;
	return 0;
}

int main(int argc, char *argv[]) {
	struct sigaction sa_ign = { .sa_handler = SIG_IGN };
	sigaction(SIGCHLD, &sa_ign, NULL);

	struct state state = {0};
	wl_list_init(&state.heads);
	state.running = true;
	state.timeout_ms = 5000;
	state.internal_display = "eDP-1";

	int opt;
	while ((opt = getopt(argc, argv, "hi:t:s:")) != -1) {
		switch (opt) {
		case 'i':
			state.internal_display = optarg;
			break;
		case 't':
			state.timeout_ms = atoi(optarg);
			if (state.timeout_ms <= 0) {
				fprintf(stderr, "invalid timeout: %s\n", optarg);
				return 1;
			}
			break;
		case 's':
			state.sleep_cmd = optarg;
			break;
		case 'h':
		default:
			usage();
			return opt == 'h' ? 0 : 1;
		}
	}

	if (state.sleep_cmd == NULL) {
		fprintf(stderr, "Must specify a sleep command\n");
		return EXIT_FAILURE;
	}

	state.display = wl_display_connect(NULL);
	if (state.display == NULL) {
		fprintf(stderr, "failed to connect to Wayland display\n");
		return 1;
	}

	state.event_loop = wl_event_loop_create();
	if (state.event_loop == NULL) {
		fprintf(stderr, "failed to create event loop\n");
		return 1;
	}

	state.display_event_source = wl_event_loop_add_fd(state.event_loop,
		wl_display_get_fd(state.display),
		WL_EVENT_READABLE, display_event, &state);

	wl_event_loop_add_signal(state.event_loop, SIGINT, handle_signal, &state);
	wl_event_loop_add_signal(state.event_loop, SIGTERM, handle_signal, &state);

	struct wl_registry *registry = wl_display_get_registry(state.display);
	wl_registry_add_listener(registry, &registry_listener, &state);
	wl_display_roundtrip(state.display);

	if (state.output_manager == NULL) {
		fprintf(stderr, "compositor lacks wlr-output-management support\n");
		return 1;
	}

	fprintf(stderr, "yasumi started\n");
	while (state.running) {
		wl_display_flush(state.display);
		wl_event_loop_dispatch(state.event_loop, -1);
	}

	// Cleanup
	if (state.sleep_timer != NULL) {
		wl_event_source_remove(state.sleep_timer);
	}
	wl_event_source_remove(state.display_event_source);

	struct output_head *head, *tmp;
	wl_list_for_each_safe(head, tmp, &state.heads, link) {
		wl_list_remove(&head->link);
		zwlr_output_head_v1_destroy(head->head);
		free(head->name);
		free(head);
	}

	zwlr_output_manager_v1_destroy(state.output_manager);
	wl_registry_destroy(registry);
	wl_event_loop_destroy(state.event_loop);
	wl_display_disconnect(state.display);

	return 0;
}
