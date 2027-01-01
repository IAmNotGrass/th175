"""Stage the explicit local header inputs to a compiler invocation."""
from hashlib import sha256
from pathlib import Path
import re


_HEADER_NAME = re.compile(r"[A-Za-z0-9_][A-Za-z0-9_.-]*\.hpp")
_WINDOWS_DEVICE = re.compile(r"(?:con|prn|aux|nul|com[1-9]|lpt[1-9])(?:\.|$)")


def header_names(headers):
    if not isinstance(headers, (list, tuple)):
        raise ValueError("local headers must be a list of basenames")
    seen = {"avs_abi.hpp"}
    for name in headers:
        if not isinstance(name, str) or not _HEADER_NAME.fullmatch(name):
            raise ValueError(f"invalid local header: {name!r}")
        folded = name.casefold()
        if folded in seen or _WINDOWS_DEVICE.match(folded):
            raise ValueError(f"invalid or duplicate local header: {name!r}")
        seen.add(folded)
        yield name


def copy_headers(module_dir, directory, headers, *, regular_only=False):
    """Copy only named module-local headers and hash the bytes passed to the compiler."""
    hashes = {}
    for name in headers:
        if (not isinstance(name, str) or Path(name).name != name or not name.endswith(".hpp")
                or name in hashes or name == "avs_abi.hpp" or "\\" in name or ":" in name):
            raise ValueError(f"invalid local header: {name!r}")
        source = module_dir / name
        if source.is_symlink():
            raise ValueError(f"symlink in local header: {name}")
        if regular_only and not source.is_file():
            raise ValueError(f"missing or non-regular local header: {name}")
        data = source.read_bytes()
        with (directory / name).open("xb") as out:
            out.write(data)
        hashes[name] = sha256(data).hexdigest()
    return hashes
