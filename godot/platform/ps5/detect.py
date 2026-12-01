# PS5 homebrew title: Godot built with the PS5 payload SDK, drawing with RADV (PS5_Vulkan).
# SCons only builds the libraries and objects: LINK is set by build.sh to a script that records the link line, and
# tools/link-title.sh links the signed title.
import os


def get_name():
    return "PS5"


def can_build():
    return os.path.isfile(os.environ.get("PS5_PAYLOAD_SDK", "") + "/bin/prospero-clang")


def get_opts():
    return []


def get_doc_classes():
    return []


def get_doc_path():
    return "doc_classes"


def get_flags():
    return {
        "arch": "x86_64",
        "supported": ["mono"],
        "vulkan": True,
        "opengl3": False,
        "d3d12": False,
        "metal": False,
        "use_volk": True,
    }


def configure(env):
    sdk = os.environ["PS5_PAYLOAD_SDK"]
    env["CC"] = sdk + "/bin/prospero-clang"
    env["CXX"] = sdk + "/bin/prospero-clang++"
    env["AR"] = sdk + "/bin/prospero-ar"
    env["RANLIB"] = sdk + "/bin/prospero-ranlib"
    env["LINK"] = os.environ["PS5_LINK_RECORDER"]
    env["ENV"]["PS5_PAYLOAD_SDK"] = sdk
    env.Prepend(CPPPATH=["#platform/ps5"])
    env.Append(
        CPPDEFINES=[
            "PS5_ENABLED",
            "UNIX_ENABLED",
            "VULKAN_ENABLED",
            "RD_ENABLED",
            "UNIX_SOCKET_UNAVAILABLE",
        ]
    )
    env.Append(CCFLAGS=["-march=znver2"])
