"""Compile a standalone i386 COFF translation unit using the local clang-cl."""
from hashlib import file_digest, sha256
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from local_headers import copy_headers, header_names


# System Clang 23 uses these two libraries.
LIBRARIES = {
    "libclang-cpp.so.23.1": "c19b18002c63873b64ae619839d67327cb6e760801f6ec0008cfd56e37d3300a",
    "libLLVM.so.23.1": "edd0ff8c7e5144d01045164ddb2a32c472e9f27a608987859ed4885ee122db2a",
}

CLANG14_SHA256 = "eafe816623c88572d0e8bda25b1ff7a1a35140604a1d06c1205a9fb9052c7a8b"
CLANG14_LIBRARIES = {
    "libclang-cpp.so.14": "be13aefc57af4eb9f10a727cf4123ee60adff6cc7bb0f290e1f442835ebaf1ab",
    "libLLVM-14.so": "cb3a37629bac58d6be3248e06ffdb92248d2eafd43fe8b078419ac216710317f",
    "libxml2.so.2": "6f9e088178bf03ec793c68c224304123aa357c4613a087ae414c2d1f5c283b22",
    "libicuuc.so.72": "03dc16eb6e189eb443d72b5c252ea85a530688033d42b412c39ccdd83cd8448d",
    "libicudata.so.72": "6c43dcee952b6cfb2be3ba731a52440ada1da4acae759d7b04613b4a49e59bc0"
}


def default_compiler(expected):
    if expected == CLANG14_SHA256:
        return Path(__file__).resolve().parents[1] / "work/matching/clang-14.0.6/bin/clang-cl"
    return Path("/usr/bin/clang-cl")


def verify_libraries(directory, libraries=None):
    if libraries is None:
        libraries = LIBRARIES
    for name, expected in libraries.items():
        with (directory / name).open("rb") as stream:
            if file_digest(stream, "sha256").hexdigest() != expected:
                raise ValueError(f"wrong clang library SHA-256: {name}")


def validate_clang_headers(config):
    """Check header lists up front, including across independently staged units."""
    spelling = {}
    groups = [config.get("clang_headers", ()),
              *(unit.get("headers", ()) for unit in config.get("clang_units", {}).values())]
    for headers in groups:
        for name in header_names(headers):
            if spelling.setdefault(name.casefold(), name) != name:
                raise ValueError(f"ambiguous local header spelling: {name!r}")


def compile_object(compiler, source, flags, expected, *, module_dir=None, headers=()):
    headers = tuple(header_names(headers))
    if headers and module_dir is None:
        raise ValueError("local headers need a module directory")
    compiler = compiler.absolute()
    if sha256(compiler.read_bytes()).hexdigest() != expected:
        raise ValueError("wrong compiler SHA-256")
    if expected == CLANG14_SHA256:
        library_dir = compiler.parent.parent / "lib"
        libraries = CLANG14_LIBRARIES
        # The isolated Clang 14 driver predates --no-default-config.
        if any(compiler.parent.glob("*.cfg")):
            raise ValueError("unexpected configuration beside Clang 14")
        config_flags = []
    else:
        library_dir = Path("/usr/lib")
        libraries = LIBRARIES
        config_flags = ["--no-default-config"]
    verify_libraries(library_dir, libraries)
    with TemporaryDirectory() as directory:
        root = Path(directory)
        (root / "model.cpp").write_bytes(source)
        hashes = copy_headers(module_dir, root, headers, regular_only=True) if headers else {}
        command = [str(compiler), "--driver-mode=cl", *config_flags,
                   "--target=i686-pc-windows-msvc", "/c", "/X", "/Zl", "/Brepro",
                   *flags, "/Fomodel.obj", "model.cpp"]
        # Ignore inherited CL, INCLUDE, CCC_OVERRIDE_OPTIONS and related options.
        result = subprocess.run(command, cwd=root, capture_output=True, timeout=90,
                                env={"LC_ALL": "C", "LD_LIBRARY_PATH": str(library_dir), "TMPDIR": directory})
        log = (result.stdout + result.stderr).decode(errors="replace").strip()
        if result.returncode:
            raise ValueError(f"clang-cl exit {result.returncode}: {log}")
        build = {
            "compiler_sha256": expected, "library_sha256": libraries,
            "source_sha256": sha256(source).hexdigest(), "steps": [{"command": command, "log": log}],
        }
        if hashes:
            build["headers"] = hashes
        return (root / "model.obj").read_bytes(), build
