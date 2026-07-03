#include "dbus.h"

#include <stdlib.h>
#include <string.h>
#include <dbus/dbus.h>

#include <stdio.h>

static void handle_metadata_art(DBusMessageIter* entry, core_t *core)
{
	if (dbus_message_iter_get_arg_type(entry) == DBUS_TYPE_VARIANT)
	{
		DBusMessageIter variant;
		dbus_message_iter_recurse(entry, &variant);
		if (dbus_message_iter_get_arg_type(&variant) == DBUS_TYPE_STRING)
		{
			const char* url;
			dbus_message_iter_get_basic(&variant, &url);
			
			if (core->player_url) free(core->player_url);
			core->player_url = strdup(url);
			core_set_change(core, ui_panel_player_cover_new);
		}
	}
}
static void handle_metadata_artist(DBusMessageIter* entry, core_t *core)
{
	if (dbus_message_iter_get_arg_type(entry) == DBUS_TYPE_VARIANT)
	{
		DBusMessageIter variant, array;
		dbus_message_iter_recurse(entry, &variant);
		if (dbus_message_iter_get_arg_type(&variant) == DBUS_TYPE_ARRAY)
		{
			dbus_message_iter_recurse(&variant, &array);
			while (dbus_message_iter_get_arg_type(&array) == DBUS_TYPE_STRING)
			{
				const char* artist;
				dbus_message_iter_get_basic(&array, &artist);
				dbus_message_iter_next(&array);

                if (core->player_artist) free(core->player_artist);
                core->player_artist = strdup(artist);
				core_set_change(core, ui_panel_player_text);
			}
		}
	}
}
static void handle_metadata_title(DBusMessageIter* entry, core_t *core)
{
	if (dbus_message_iter_get_arg_type(entry) == DBUS_TYPE_VARIANT)
	{
		DBusMessageIter variant;
		dbus_message_iter_recurse(entry, &variant);
		if (dbus_message_iter_get_arg_type(&variant) == DBUS_TYPE_STRING)
		{
			const char* title;
			dbus_message_iter_get_basic(&variant, &title);

            if (core->player_title) free(core->player_title);
            core->player_title = strdup(title);
			core_set_change(core, ui_panel_player_text);
		}
	}
}
static void handle_metadata_duration(DBusMessageIter* entry, core_t *core)
{
	if (dbus_message_iter_get_arg_type(entry) == DBUS_TYPE_VARIANT)
	{
		DBusMessageIter variant;
		dbus_message_iter_recurse(entry, &variant);
		if (dbus_message_iter_get_arg_type(&variant) == DBUS_TYPE_UINT64)
		{
			uint64_t duration = 0;
			dbus_message_iter_get_basic(&variant, &duration);

            core->player_target = duration / 1000.0f;
            core->player_current = 0;
            core_set_change(core, ui_panel_player_progress);
		}
	}
}

static void handle_metadata(DBusMessageIter* iter, core_t *core)
{
	DBusMessageIter dict, entry, variant;
	const char* key;

	if (dbus_message_iter_get_arg_type(iter) != DBUS_TYPE_VARIANT) return;
	dbus_message_iter_recurse(iter, &variant);
	if (dbus_message_iter_get_arg_type(&variant) != DBUS_TYPE_ARRAY) return;

	dbus_message_iter_recurse(&variant, &dict);
	while (dbus_message_iter_get_arg_type(&dict) == DBUS_TYPE_DICT_ENTRY)
	{
		dbus_message_iter_recurse(&dict, &entry);
		dbus_message_iter_get_basic(&entry, &key);
		dbus_message_iter_next(&entry);

		if (strcmp(key, "xesam:artist") == 0)
		{
			handle_metadata_artist(&entry, core);
		} 
		else if (strcmp(key, "xesam:title") == 0) 
		{
			handle_metadata_title(&entry, core);
		} 
		if (strcmp(key, "mpris:length") == 0)
		{
			handle_metadata_duration(&entry, core);
		}
		else if (strcmp(key, "mpris:artUrl") == 0)
		{
			handle_metadata_art(&entry, core);
		}

		dbus_message_iter_next(&dict);
	}
}
static void handle_position(DBusMessageIter* iter, core_t *core)
{
	uint64_t pos = 0;
	if (dbus_message_iter_get_arg_type(iter) == DBUS_TYPE_VARIANT)
	{
		DBusMessageIter variant;
		dbus_message_iter_recurse(iter, &variant);
		dbus_message_iter_get_basic(&variant, &pos);

		core->player_current = pos / 1000.0f;
	}
}
static void handle_status(DBusMessageIter* iter, core_t *core)
{
	const char* status;
	if (dbus_message_iter_get_arg_type(iter) == DBUS_TYPE_VARIANT)
	{
		DBusMessageIter variant;
		dbus_message_iter_recurse(iter, &variant);
		dbus_message_iter_get_basic(&variant, &status);

		if (!strcmp(status, "Playing"))
		{
			button_set_activ(core, button_panel_player_m, 1);
		}
		else
		{
			button_set_activ(core, button_panel_player_m, 0);
		}
	}
}

static void handle_message(DBusMessage* msg, core_t *core)
{
	DBusMessageIter args;
	const char* interface_name;

	if (!dbus_message_iter_init(msg, &args)) return;
	dbus_message_iter_get_basic(&args, &interface_name);
	
	dbus_message_iter_next(&args);
	if (dbus_message_iter_get_arg_type(&args) != DBUS_TYPE_ARRAY) return;

	DBusMessageIter dict;
	dbus_message_iter_recurse(&args, &dict);

	while (dbus_message_iter_get_arg_type(&dict) == DBUS_TYPE_DICT_ENTRY)
	{
		DBusMessageIter dict_entry;
		dbus_message_iter_recurse(&dict, &dict_entry);

		const char* property_name;
		dbus_message_iter_get_basic(&dict_entry, &property_name);
		dbus_message_iter_next(&dict_entry);

		if (strcmp(property_name, "Metadata") == 0)
		{
			handle_metadata(&dict_entry, core);
		} 
		else if (strcmp(property_name, "Position") == 0)
		{
			handle_position(&dict_entry, core);
		}
		else if (strcmp(property_name, "PlaybackStatus") == 0)
		{
			handle_status(&dict_entry, core);
		}

		dbus_message_iter_next(&dict);
	}
}

static void create_metadata(DBusConnection *dbus_conn, core_t *core)
{
	DBusMessage* msg;
	DBusMessage* reply;
	DBusMessageIter args;
	DBusError err;
	dbus_error_init(&err);

	msg = dbus_message_new_method_call(
		"org.mpris.MediaPlayer2.spotify",
		"/org/mpris/MediaPlayer2",
		"org.freedesktop.DBus.Properties",
		"Get"
	);

	const char* property = "Metadata";
	const char* argument = "org.mpris.MediaPlayer2.Player";
	dbus_message_append_args(msg, DBUS_TYPE_STRING, &argument,
		DBUS_TYPE_STRING, &property, DBUS_TYPE_INVALID);

	reply = dbus_connection_send_with_reply_and_block(dbus_conn, msg, -1, &err);
	if (!reply) return dbus_error_free(&err);

	dbus_message_iter_init(reply, &args);
	handle_metadata(&args, core);
	dbus_message_unref(reply);
	dbus_message_unref(msg);
}
static void create_position(DBusConnection *dbus_conn, core_t *core)
{
	DBusMessage* msg;
	DBusMessage* reply;
	DBusMessageIter args;
	DBusError err;
	dbus_error_init(&err);

	msg = dbus_message_new_method_call(
		"org.mpris.MediaPlayer2.spotify",
		"/org/mpris/MediaPlayer2",
		"org.freedesktop.DBus.Properties",
		"Get"
	);

	const char* property = "Position";
	const char* argument = "org.mpris.MediaPlayer2.Player";
	dbus_message_append_args(msg,
		DBUS_TYPE_STRING, &argument,
		DBUS_TYPE_STRING, &property,
		DBUS_TYPE_INVALID);

	reply = dbus_connection_send_with_reply_and_block(dbus_conn, msg, -1, &err);
	if (!reply) return dbus_error_free(&err);

	dbus_message_iter_init(reply, &args);
	handle_position(&args, core);
	dbus_message_unref(reply);
	dbus_message_unref(msg);
}
static void create_status(DBusConnection *dbus_conn, core_t *core)
{
	DBusMessage* msg;
	DBusMessage* reply;
	DBusMessageIter args;
	DBusError err;
	dbus_error_init(&err);

	msg = dbus_message_new_method_call(
		"org.mpris.MediaPlayer2.spotify",
		"/org/mpris/MediaPlayer2",
		"org.freedesktop.DBus.Properties",
		"Get"
	);

	const char* property = "PlaybackStatus";
	const char* argument = "org.mpris.MediaPlayer2.Player";
	dbus_message_append_args(msg, DBUS_TYPE_STRING, &argument,
		DBUS_TYPE_STRING, &property, DBUS_TYPE_INVALID);

	reply = dbus_connection_send_with_reply_and_block(dbus_conn, msg, -1, &err);
	if (!reply) return dbus_error_free(&err);

	dbus_message_iter_init(reply, &args);
	handle_status(&args, core);
	dbus_message_unref(reply);
	dbus_message_unref(msg);
}

int create_dbus(core_t *core)
{
	DBusError err;
	dbus_error_init(&err);

	core->dbus_conn = dbus_bus_get(DBUS_BUS_SESSION, &err);
	if (!core->dbus_conn)
	{
		dbus_error_free(&err);
		exit(-1);
	}

	dbus_bus_add_match(core->dbus_conn,
		"type='signal',"
		"interface='org.freedesktop.DBus.Properties',"
		"sender='org.mpris.MediaPlayer2.spotify'",
		&err);
	dbus_connection_flush(core->dbus_conn);
	
	create_metadata(core->dbus_conn, core);
	create_position(core->dbus_conn, core);
	create_status(core->dbus_conn, core);

	int fd;
	dbus_connection_get_unix_fd(core->dbus_conn, &fd);
	return fd;
}
void handle_dbus(core_t *core)
{
	dbus_connection_read_write_dispatch(core->dbus_conn, 0);

	DBusMessage* msg;
	while ((msg = dbus_connection_pop_message(core->dbus_conn)))
	{
		if (dbus_message_is_signal(msg, 
			"org.freedesktop.DBus.Properties", "PropertiesChanged"))
		{
			handle_message(msg, core);
		}
		dbus_message_unref(msg);
	}
}

void dbus_send(core_t *core, const char* method)
{
	DBusMessage* msg;
	DBusMessage* reply;
	DBusError err;
	dbus_error_init(&err);

	msg = dbus_message_new_method_call(
		"org.mpris.MediaPlayer2.spotify",
		"/org/mpris/MediaPlayer2",
		"org.mpris.MediaPlayer2.Player",
		method
	);

	if (!msg) return;

	reply = dbus_connection_send_with_reply_and_block(
        core->dbus_conn, msg, 1000, &err);
	dbus_message_unref(msg);

	if (!reply) return dbus_error_free(&err);

	dbus_message_unref(reply);

	create_position(core->dbus_conn, core);
}
