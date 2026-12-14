import St from 'gi://St';
import Clutter from 'gi://Clutter';
import Gio from 'gi://Gio';
import GLib from 'gi://GLib';
import {Extension} from 'resource:///org/gnome/shell/extensions/extension.js';
import * as Main from 'resource:///org/gnome/shell/ui/main.js';
import * as PanelMenu from 'resource:///org/gnome/shell/ui/panelMenu.js';

const DBUS_NAME = 'org.trafficmonitor.Daemon';
const DBUS_PATH = '/org/trafficmonitor/Daemon';
const DBUS_IFACE = 'org.trafficmonitor.Daemon';

export default class TrafficMonitorExtension extends Extension {
    enable() {
        this._indicator = new PanelMenu.Button(0.0, this.metadata.name, false);
        this._label = new St.Label({
            text: 'TM: --',
            y_align: Clutter.ActorAlign.CENTER,
        });
        this._indicator.add_child(this._label);
        Main.panel.addToStatusArea(this.uuid, this._indicator);

        this._poll();
        this._timerId = GLib.timeout_add_seconds(GLib.PRIORITY_DEFAULT, 1, () => {
            this._poll();
            return GLib.SOURCE_CONTINUE;
        });
    }

    _poll() {
        Gio.DBus.session.call(
            DBUS_NAME,
            DBUS_PATH,
            DBUS_IFACE,
            'GetSummary',
            null,
            null,
            Gio.DBusCallFlags.NONE,
            500,
            null,
            (conn, res) => {
                if (!this._label) {
                    return;
                }
                try {
                    const reply = conn.call_finish(res);
                    const [summary] = reply.deep_unpack();
                    this._label.set_text(summary || 'TM: --');
                } catch (_err) {
                    this._label.set_text('TM: offline');
                }
            }
        );
    }

    disable() {
        if (this._timerId) {
            GLib.source_remove(this._timerId);
            this._timerId = null;
        }
        if (this._indicator) {
            this._indicator.destroy();
            this._indicator = null;
        }
        this._label = null;
    }
}
