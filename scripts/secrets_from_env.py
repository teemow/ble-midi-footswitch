"""Secrets and the upload address for the footswitch, from the environment.

The passwords and WiFi networks never live in a file in this repository or
next to it. Put them in the environment for the one build (for example
straight from a password manager), and this script turns them into build
flags for the project's own sources:

  THREEFOOT_OTA_PASSWORD   password the firmware accepts for OTA uploads
  THREEFOOT_AP_PASSWORD    passphrase of the WiFi setup portal (AP "THREE")
  THREEFOOT_WIFI_NETWORKS  JSON list of [ssid, password] pairs the footswitch
                           roams between, e.g. [["home","..."],["band","..."]]
  THREEFOOT_OTA_AUTH       optional: the OTA password the device runs now, for
                           the upload that changes it (defaults to
                           THREEFOOT_OTA_PASSWORD)
  THREEFOOT_HOST_IP        this computer's address on the footswitch's network,
                           for an upload over WiFi: the footswitch fetches the
                           image from there

Without them the firmware still compiles, with placeholder passwords and no
WiFi networks, but uploading that build is refused: the footswitch would drop
off its WiFi and OTA.
"""
import json
import os
import shlex
import sys

Import("env", "projenv")  # noqa: F821 (provided by PlatformIO)

NAMES = ("THREEFOOT_OTA_PASSWORD", "THREEFOOT_AP_PASSWORD", "THREEFOOT_WIFI_NETWORKS")


def fail(message):
    sys.stderr.write("secrets_from_env: %s\n" % message)
    env.Exit(1)


def c_string(value):
    # Every byte as a three-digit octal escape: the literal holds no spaces,
    # quotes or $, so it passes SCons and the shell unchanged.
    return '"' + "".join("\\%03o" % b for b in value.encode("utf-8")) + '"'


def define(name, value):
    # Single quotes keep the shell off the backslashes.
    projenv.Append(CPPDEFINES=[(name, "'%s'" % value)])


def wifi_networks(raw):
    try:
        nets = json.loads(raw)
    except ValueError:
        fail("THREEFOOT_WIFI_NETWORKS is not JSON")
    if not isinstance(nets, list) or not all(
        isinstance(n, list) and len(n) == 2 and all(isinstance(s, str) for s in n)
        for n in nets
    ):
        fail("THREEFOOT_WIFI_NETWORKS must be a list of [ssid, password] pairs")
    return "".join("WIFI_NET(%s,%s)" % (c_string(s), c_string(p)) for s, p in nets)


environ = os.environ
values = {name: environ.get(name, "") for name in NAMES}
missing = [name for name, value in values.items() if not value]

if values["THREEFOOT_OTA_PASSWORD"]:
    define("OTA_PASSWORD", c_string(values["THREEFOOT_OTA_PASSWORD"]))
if values["THREEFOOT_AP_PASSWORD"]:
    define("AP_PASSWORD", c_string(values["THREEFOOT_AP_PASSWORD"]))
if values["THREEFOOT_WIFI_NETWORKS"]:
    define("WIFI_NETWORKS", wifi_networks(values["THREEFOOT_WIFI_NETWORKS"]))

if "upload" in COMMAND_LINE_TARGETS:  # noqa: F821 (provided by SCons)
    if missing:
        fail("refusing to upload without %s" % ", ".join(missing))
    if env.subst("$UPLOAD_PROTOCOL") == "espota":
        host_ip = environ.get("THREEFOOT_HOST_IP")
        if not host_ip:
            fail("refusing to upload over WiFi without THREEFOOT_HOST_IP, "
                 "this computer's address on the footswitch's network")
        auth = environ.get("THREEFOOT_OTA_AUTH") or values["THREEFOOT_OTA_PASSWORD"]
        # espota's --debug logs every option, the password included.
        flags = [f for f in env["UPLOADERFLAGS"] if f != "--debug"]
        # SCons expands $, so double it after quoting for the shell.
        flags.append("--host_ip=" + shlex.quote(host_ip))
        flags.append("--auth=" + shlex.quote(auth).replace("$", "$$"))
        env.Replace(UPLOADERFLAGS=flags)
elif missing:
    print("secrets_from_env: %s not set; placeholder passwords, no WiFi networks"
          % ", ".join(missing))
