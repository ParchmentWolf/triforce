"""(Triforce) The Archipelago connector (host/ap_client.c; no game, no server): what it is built from and what it says.

- Mbed TLS 3.6.2 and cJSON 1.7.18 vendored with their licenses, built with the host (nx2/build.py), Windows linking crypt32
  for its root certificates;
- wss:// first, ws:// when the server takes no TLS, the server's certificate checked against the system's roots;
- the websocket's upgrade checked (Sec-WebSocket-Accept), our frames masked, pings answered;
- RoomInfo answered with Connect as the game Triforce (the slot's name the page's Player, its slot data asked for), and
  Connected's slot data kept (its patch said); ConnectionRefused's errors told apart;
- the menu's Connect asks (HOS_OPT_AP_CONNECT_ASK) and is told the state (HOS_OPT_AP_STATE), the present's hook runs it.

python -I -B tests/test_ap_client.py
"""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
fails = []


def check(cond, what):
    if not cond:
        fails.append(what)
        print("FAIL: " + what)


def main():
    tp = ROOT / "third_party"
    check((tp / "mbedtls" / "LICENSE").is_file() and (tp / "mbedtls" / "library" / "ssl_tls.c").is_file()
          and '#define MBEDTLS_VERSION_STRING         "3.6.2"' in (tp / "mbedtls" / "include" / "mbedtls" / "build_info.h").read_text(),
          "third_party/mbedtls: not Mbed TLS 3.6.2 with its license")
    check((tp / "cjson" / "LICENSE").is_file() and "CJSON_VERSION_PATCH 18" in (tp / "cjson" / "cJSON.h").read_text(),
          "third_party/cjson: not cJSON 1.7.18 with its license")
    build = (ROOT / "nx2" / "build.py").read_text(encoding="utf-8")
    check('"mbedtls_" + f[:-2] + ".o"' in build and 'os.path.join(CJSON, "cJSON.c")' in build and '"-lcrypt32"' in build
          and '"-I" + os.path.join(MBEDTLS, "include"), "-I" + CJSON]' in build, "build.py: Mbed TLS or cJSON not built, or crypt32 not linked")
    src = (ROOT / "host" / "ap_client.c").read_text(encoding="utf-8")
    check("MBEDTLS_SSL_VERIFY_REQUIRED" in src and "load_roots(&c->roots)" in src and "CertOpenSystemStoreA(0, \"ROOT\")" in src
          and '"/etc/ssl/certs/ca-certificates.crt"' in src, "ap_client.c: the server's certificate not checked against the system's roots")
    check("if (pass == 0 && !tls_start(&c, host, &why))" in src and "continue;   /* (no TLS there: ws:// next) */" in src,
          "ap_client.c: not wss:// first, then ws://")
    check("258EAFA5-E914-47DA-95CA-C5AB0DC85B11" in src and "sec-websocket-accept:" in src, "ap_client.c: the upgrade's answer not checked")
    check("head[h++] = (uint8_t)(0x80 | n);" in src and "body[i] = p[i] ^ mask[i & 3];" in src and "ws_frame(c, rng, 0xA, body" in src,
          "ap_client.c: our frames not masked, or a ping not answered")
    check('cJSON_AddStringToObject(cmd, "game", "Ocarina of Time NX2");' in src and 'cJSON_AddStringToObject(cmd, "name", slot);' in src
          and 'cJSON_AddBoolToObject(cmd, "slot_data", 1);' in src and 'cJSON_AddNumberToObject(cmd, "items_handling", 5);' in src,
          "ap_client.c: Connect not as the game Triforce, the page's slot, its slot data asked for")
    check('!strcmp(name->valuestring, "Connected")' in src and "slot_data = text" in src and '"patch"' in src,
          "ap_client.c: Connected's slot data not kept")
    check('"InvalidSlot"' in src and '"InvalidGame"' in src and '"InvalidPassword"' in src, "ap_client.c: refusals not told apart")
    check("rx_option(HOS_OPT_AP_CONNECT_ASK, 0)" in src and "rx_option_set(HOS_OPT_AP_STATE, (int)now)" in src,
          "ap_client.c: not asked by the menu, or the menu not told")
    check("hos_ap_client_frame();" in (ROOT / "host" / "nvn_native.c").read_text(encoding="utf-8"), "nvn_native.c: the connector's frame not run")
    menu = (ROOT / "gpu" / "vk" / "vk_menu.cpp").read_text(encoding="utf-8")
    check("ap_connect_ask.store(st == HOS_AP_CONNECTING || st == HOS_AP_CONNECTED" in menu and "if (id == HOS_OPT_AP_STATE)" in menu,
          "vk_menu.cpp: Connect does not ask, or its state not taken")
    check("if (id == HOS_OPT_AP_CONNECT_ASK) return menu_take_ap_connect_ask();" in (ROOT / "gpu" / "vk" / "vk_replay.cpp").read_text(encoding="utf-8"),
          "vk_replay.cpp: the ask not answered")
    check("int hos_ap_client_log(char *out, int cap)" in src and "int hos_ap_client_say(const char *text)" in src and "AP_LINES = 200" in src,
          "ap_client.c: no Console log, or nothing to say with")
    check('cJSON_AddStringToObject(cmd, "cmd", "Say");' in src and "if (r == 0) says_send(c);" in src, "ap_client.c: the Console's lines not sent as Say")
    check('"GetDataPackage"' in src and '!strcmp(name->valuestring, "DataPackage")' in src and '!strcmp(name->valuestring, "PrintJSON")' in src
          and '!strcmp(type, "item_id")' in src and '!strcmp(type, "location_id")' in src and '!strcmp(type, "player_id")' in src,
          "ap_client.c: PrintJSON's ids not named from the room's DataPackage and players")
    net = (ROOT / "host" / "netplay.c").read_text(encoding="utf-8")
    check("return hos_ap_client_log(text, capacity);" in net and "return hos_ap_client_say(text);" in net, "netplay.c: the Console's ops not handed to the connector")
    check('kApConsole[] = "Console"' in menu and 'MENU_HEADING(TAB_NP_AP, "Server")' in menu and "{TAB_NP_AP, kApConsole," in menu and "if (r.name == kApConsole) return AP_FIELD_SAY;" in menu
          and "host->netplay(HOS_NETPLAY_AP_SAY" in menu and "host->netplay(HOS_NETPLAY_AP_LOG" in menu,
          "vk_menu.cpp: no Console row under Server, or its log not shown, or its line not sent")
    check('cJSON_AddStringToObject(cmd, "password", pass);' in src and '"ap_password=", 12' in src and 'snprintf(host, hcap, "archipelago.gg")' in src,
          "ap_client.c: the page's Password not sent, or archipelago.gg not the default Host")
    check('kApIp[] = "Host"' in menu and 'kApConsole[] = "Console"' in menu and "{TAB_NP_AP, kApPassword," in menu and "{TAB_NP_AP, kApDefaults," in menu
          and '"ap_password"' in menu and "else if (press[7] && r.name == kApDefaults)" in menu,
          "vk_menu.cpp: the Archipelago rows not Host, Port, Password, Default Settings, Connect, Console")
    check("Sec-WebSocket-Extensions: permessage-deflate; client_no_context_takeover; " in src and "stbi_zlib_decode_noheader_malloc(msg" in src
          and '"\\x00\\x00\\xff\\xff\\x03\\x00"' in src and "#define STB_IMAGE_STATIC" in src and 'strstr(line, "server_no_context_takeover")' in src,
          "ap_client.c: compressed messages (permessage-deflate) not offered, or not inflated each alone")
    check("int hos_ap_client_toast(int k, char *out, int cap)" in src and 'snprintf(t, sizeof t, "Sent %s to %s"' in src
          and '!strcmp(ty->valuestring, "ItemSend")' in src and "ap_toast(t);" in src, "ap_client.c: no notices for items received or sent")
    check("return hos_ap_client_toast(field, text, capacity);" in (ROOT / "host" / "netplay.c").read_text(encoding="utf-8"), "netplay.c: the notices' op not handed over")
    check("void draw_ap_toasts(ui::Ctx& c)" in menu and "const float x = c.w - (w + margin) * in;" in menu and "c.h * 0.5f - (total - gap) * 0.5f" in menu
          and "if (s.ap_toast) draw_ap_toasts(c);" in menu, "vk_menu.cpp: the notices not slid in from the right at the middle")
    if fails:
        sys.exit(1)
    print("archipelago connector: TLS then plain, the websocket checked, Connect as Triforce, the slot data kept")
    print("PASS")


if __name__ == "__main__":
    main()
