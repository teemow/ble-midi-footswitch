"""The firmware version of the build, from `git describe` of this checkout.

It becomes FW_VERSION for the project's own sources: the Device Information
Service reports it as the firmware revision and GET /ble prints it, so what a
footswitch runs can be read from it.
"""
import subprocess

Import("projenv")  # noqa: F821 (provided by PlatformIO)

try:
    version = subprocess.check_output(
        ["git", "describe", "--always", "--dirty"],
        cwd=projenv.subst("$PROJECT_DIR"),  # noqa: F821
        text=True,
    ).strip()
except (OSError, subprocess.CalledProcessError):
    version = "unknown"

projenv.Append(CPPDEFINES=[("FW_VERSION", projenv.StringifyMacro(version))])  # noqa: F821
