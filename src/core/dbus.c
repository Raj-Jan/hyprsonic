#include "core.h"
#include "dbus.h"
#include "task.h"

#include <stdlib.h>
#include <string.h>
#include <dbus/dbus.h>

static void handle_metadata_url(DBusMessageIter* entry, const char **str)
{
    if (dbus_message_iter_get_arg_type(entry) == DBUS_TYPE_VARIANT)
    {
        DBusMessageIter variant;
        dbus_message_iter_recurse(entry, &variant);
        if (dbus_message_iter_get_arg_type(&variant) == DBUS_TYPE_STRING)
        {
            dbus_message_iter_get_basic(&variant, str);
        }
    }
}
static void handle_metadata_title(DBusMessageIter* entry, const char **str)
{
    if (dbus_message_iter_get_arg_type(entry) == DBUS_TYPE_VARIANT)
    {
        DBusMessageIter variant;
        dbus_message_iter_recurse(entry, &variant);
        if (dbus_message_iter_get_arg_type(&variant) == DBUS_TYPE_STRING)
        {
            dbus_message_iter_get_basic(&variant, str);
        }
    }
}
static void handle_metadata_artist(DBusMessageIter* entry, const char **str)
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
                dbus_message_iter_get_basic(&array, str);
                dbus_message_iter_next(&array);
            }
        }
    }
}
static void handle_metadata_duration(DBusMessageIter* entry, uint64_t *val)
{
    if (dbus_message_iter_get_arg_type(entry) == DBUS_TYPE_VARIANT)
    {
        DBusMessageIter variant;
        dbus_message_iter_recurse(entry, &variant);
        if (dbus_message_iter_get_arg_type(&variant) == DBUS_TYPE_UINT64)
        {
            dbus_message_iter_get_basic(&variant, val);
        }
    }
}

static void handle_metadata(DBusMessageIter* iter, core_t *core)
{
    DBusMessageIter dict, entry, variant;
    const char *key = 0;
    const char *url = 0;
    const char *title = 0;
    const char *artist = 0;
    uint64_t duration = 0;

    if (dbus_message_iter_get_arg_type(iter) != DBUS_TYPE_VARIANT) return;
    dbus_message_iter_recurse(iter, &variant);
    if (dbus_message_iter_get_arg_type(&variant) != DBUS_TYPE_ARRAY) return;

    dbus_message_iter_recurse(&variant, &dict);
    while (dbus_message_iter_get_arg_type(&dict) == DBUS_TYPE_DICT_ENTRY)
    {
        dbus_message_iter_recurse(&dict, &entry);
        dbus_message_iter_get_basic(&entry, &key);
        dbus_message_iter_next(&entry);

        if (strcmp(key, "mpris:artUrl") == 0)
        {
            handle_metadata_url(&entry, &url);
        }
        else if (strcmp(key, "xesam:title") == 0) 
        {
            handle_metadata_title(&entry, &title);
        }
        else if (strcmp(key, "xesam:artist") == 0)
        {
            handle_metadata_artist(&entry, &artist);
        } 
        else if (strcmp(key, "mpris:length") == 0)
        {
            handle_metadata_duration(&entry, &duration);
        }

        dbus_message_iter_next(&dict);
    }

    task_request(core, url)
        ? core_set_dirty(core, ui_song_cover)
        : core_set_dirty(core, ui_song_cover_over);

    char *dst = core->player_text;
    char *end = core->player_text + sizeof(core->player_text);
    while (dst < (end - 1)) // must fit two strings
    {
        const char c = *artist++;
        *dst++ = c;
        if (c) continue;

        break;
    }
    dst[-1] = '\0';

    while (dst < (end - 0))
    {
        const char c = *title++;
        *dst++ = c;
        if (c) continue;

        break;
    }
    dst[-1] = '\0';

    core->player_duration = duration / 1000;
    core->player_position = 0;
	core_set_dirty(core, ui_song_text);
	core_set_dirty(core, ui_song_position);
}
static void handle_position(DBusMessageIter* iter, core_t *core)
{
    if (dbus_message_iter_get_arg_type(iter) == DBUS_TYPE_VARIANT)
    {
        DBusMessageIter variant;
        dbus_message_iter_recurse(iter, &variant);

        uint64_t position = 0;
        dbus_message_iter_get_basic(&variant, &position);

        core->player_position = position / 1000;
	    core_set_dirty(core, ui_song_position);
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

        (strcmp(status, "Playing") == 0)
            ? core_set_activ(core, button_song_middle, 1)
            : core_set_activ(core, button_song_middle, 0);

	    core_set_dirty(core, button_song_middle);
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

int  dbus_create(core_t *core)
{
    DBusError err;
    dbus_error_init(&err);

    core->player_conn = dbus_bus_get(DBUS_BUS_SESSION, &err);

    dbus_bus_add_match(core->player_conn,
        "type='signal',"
        "interface='org.freedesktop.DBus.Properties',"
        "sender='org.mpris.MediaPlayer2.spotify'",
        &err);
    dbus_connection_flush(core->player_conn);
    
    create_metadata(core->player_conn, core);
    create_position(core->player_conn, core);
    create_status(core->player_conn, core);

    int fd;
    dbus_connection_get_unix_fd(core->player_conn, &fd);
    return fd;
}
void dbus_handle(core_t *core)
{
    dbus_connection_read_write_dispatch(core->player_conn, 0);

    DBusMessage* msg;
    while ((msg = dbus_connection_pop_message(core->player_conn)))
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
        core->player_conn, msg, 1000, &err);
	dbus_message_unref(msg);

	if (!reply) return dbus_error_free(&err);

	dbus_message_unref(reply);

	create_position(core->player_conn, core);
}
void dbus_poweroff(core_t *core)
{
	DBusMessage* msg;
	DBusMessage* reply;
	DBusError err;
	dbus_error_init(&err);

	msg = dbus_message_new_method_call(
		"org.freedesktop.login1",
		"/org/freedesktop/login1",
		"org.freedesktop.login1.Manager",
		"PowerOff"
	);

	dbus_bool_t dont_force = 0;
    uint64_t flags = 0;
	dbus_message_append_args(msg, 
		DBUS_TYPE_BOOLEAN, &dont_force,
		DBUS_TYPE_UINT64, &flags,
		DBUS_TYPE_INVALID);

	if (!msg) return;
	
	reply = dbus_connection_send_with_reply_and_block(
        core->player_conn, msg, 1000, &err);
	dbus_message_unref(msg);

	if (!reply) return dbus_error_free(&err);

	dbus_message_unref(reply);
}
