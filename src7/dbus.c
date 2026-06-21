#include "context.h"
#include "dbus.h"
#include "thread.h"

#include <stdlib.h>
#include <string.h>
#include <dbus/dbus.h>

static DBusConnection* dbus_conn;

static void handle_dbus_metadata_art(DBusMessageIter* entry)
{
	if (dbus_message_iter_get_arg_type(entry) == DBUS_TYPE_VARIANT)
	{
		DBusMessageIter variant;
		dbus_message_iter_recurse(entry, &variant);
		if (dbus_message_iter_get_arg_type(&variant) == DBUS_TYPE_STRING)
		{
			const char* url;
			dbus_message_iter_get_basic(&variant, &url);
			handle_thread(url);
		}
	}
}
static void handle_dbus_metadata_artist(DBusMessageIter* entry)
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

				if (context.player_artist) free(context.player_artist);
				context.player_artist = strdup(artist);
			}
		}
	}
}
static void handle_dbus_metadata_title(DBusMessageIter* entry)
{
	if (dbus_message_iter_get_arg_type(entry) == DBUS_TYPE_VARIANT)
	{
		DBusMessageIter variant;
		dbus_message_iter_recurse(entry, &variant);
		if (dbus_message_iter_get_arg_type(&variant) == DBUS_TYPE_STRING)
		{
			const char* title;
			dbus_message_iter_get_basic(&variant, &title);

			if (context.player_title) free(context.player_title);
			context.player_title = strdup(title);
		}
	}
}
static void handle_dbus_metadata_duration(DBusMessageIter* entry)
{
	if (dbus_message_iter_get_arg_type(entry) == DBUS_TYPE_VARIANT)
	{
		DBusMessageIter variant;
		dbus_message_iter_recurse(entry, &variant);
		if (dbus_message_iter_get_arg_type(&variant) == DBUS_TYPE_UINT64)
		{
			uint64_t duration = 0;
			dbus_message_iter_get_basic(&variant, &duration);

			context.player_target = duration / 1000.0f;
			context.player_current = 0;
		}
	}
}

static void handle_dbus_metadata(DBusMessageIter* iter)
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
			handle_dbus_metadata_artist(&entry);
		} 
		else if (strcmp(key, "xesam:title") == 0) 
		{
			handle_dbus_metadata_title(&entry);
		} 
		if (strcmp(key, "mpris:length") == 0)
		{
			handle_dbus_metadata_duration(&entry);
		}
		else if (strcmp(key, "mpris:artUrl") == 0)
		{
			handle_dbus_metadata_art(&entry);
		}

		dbus_message_iter_next(&dict);
	}
}
static void handle_dbus_position(DBusMessageIter* iter)
{
	uint64_t pos = 0;
	if (dbus_message_iter_get_arg_type(iter) == DBUS_TYPE_VARIANT)
	{
		DBusMessageIter variant;
		dbus_message_iter_recurse(iter, &variant);
		dbus_message_iter_get_basic(&variant, &pos);
		context.player_current = pos / 1000.0f;
	}
}
static void handle_dbus_status(DBusMessageIter* iter)
{
	const char* status;
	if (dbus_message_iter_get_arg_type(iter) == DBUS_TYPE_VARIANT)
	{
		DBusMessageIter variant;
		dbus_message_iter_recurse(iter, &variant);
		dbus_message_iter_get_basic(&variant, &status);

		if (button_get_activ(button_player_m) && (strcmp(status, "Playing") != 0))
		{
			button_flip_activ(button_player_m);
		}
		if (!button_get_activ(button_player_m) && (strcmp(status, "Playing") == 0))
		{
			button_flip_activ(button_player_m);
		}
	}
}

static void handle_dbus_message(DBusMessage* msg)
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
			handle_dbus_metadata(&dict_entry);
		} 
		else if (strcmp(property_name, "Position") == 0)
		{
			handle_dbus_position(&dict_entry);
		}
		else if (strcmp(property_name, "PlaybackStatus") == 0)
		{
			handle_dbus_status(&dict_entry);
		}

		dbus_message_iter_next(&dict);
	}
}

static void create_dbus_metadata()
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
	handle_dbus_metadata(&args);
	dbus_message_unref(reply);
	dbus_message_unref(msg);
}
static void create_dbus_position()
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
	handle_dbus_position(&args);
	dbus_message_unref(reply);
	dbus_message_unref(msg);
}
static void create_dbus_status()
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
	handle_dbus_status(&args);
	dbus_message_unref(reply);
	dbus_message_unref(msg);
}

int create_dbus()
{
	DBusError err;
	dbus_error_init(&err);

	dbus_conn = dbus_bus_get(DBUS_BUS_SESSION, &err);
	if (!dbus_conn)
	{
		dbus_error_free(&err);
		exit(-1);
	}

	dbus_bus_add_match(dbus_conn,
		"type='signal',"
		"interface='org.freedesktop.DBus.Properties',"
		"sender='org.mpris.MediaPlayer2.spotify'",
		&err);
	dbus_connection_flush(dbus_conn);
	
	create_dbus_metadata();
	create_dbus_position();
	create_dbus_status();

	int fd;
	dbus_connection_get_unix_fd(dbus_conn, &fd);
	return fd;
}
void handle_dbus()
{
	dbus_connection_read_write_dispatch(dbus_conn, 0);

	DBusMessage* msg;
	while ((msg = dbus_connection_pop_message(dbus_conn)))
	{
		if (dbus_message_is_signal(msg, 
			"org.freedesktop.DBus.Properties", "PropertiesChanged"))
		{
			handle_dbus_message(msg);
		}
		dbus_message_unref(msg);
	}
}

void dbus_send(const char* method)
{
	DBusMessage* msg;
	DBusMessage* reply;
	DBusError err;
	dbus_error_init(&err);

	msg = dbus_message_new_method_call(
		"org.mpris.MediaPlayer2.spotify",	   // Destination service (Spotify)
		"/org/mpris/MediaPlayer2",			  // Object path
		"org.mpris.MediaPlayer2.Player",		// Interface
		method								  // Method name (Play, Pause, Next, Previous)
	);

	if (!msg) return;

	reply = dbus_connection_send_with_reply_and_block(dbus_conn, msg, 1000, &err);
	dbus_message_unref(msg);

	if (!reply) return dbus_error_free(&err);

	dbus_message_unref(reply);
}
