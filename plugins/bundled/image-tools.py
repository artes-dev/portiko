#!/usr/bin/env python3
"""Create sibling copies of selected still images using the Portiko action protocol."""
import io
import json
import os
import resource
import stat
import sys
import warnings
from contextlib import contextmanager
from pathlib import PurePosixPath

try:
    from PIL import Image, ImageOps, UnidentifiedImageError, features
except ImportError:
    sys.exit("Image Tools requires Pillow. Install python-pillow or python3-pil.")

SUFFIX = {"resize": "resized", "convert": "converted", "compress": "compressed", "strip": "clean"}
FORMATS = {"PNG": "png", "JPEG": "jpg", "WEBP": "webp"}
FOLDER = os.O_DIRECTORY | os.O_RDONLY | os.O_NOFOLLOW
Image.MAX_IMAGE_PIXELS = 40_000_000
warnings.simplefilter("error", Image.DecompressionBombWarning)


@contextmanager
def parent_folder(root, path):
    # Recursive search can supply subfolders. Pin each component and reject links.
    fd = os.dup(root)
    try:
        for part in path.parts[:-1]:
            child = os.open(part, FOLDER, dir_fd=fd)
            os.close(fd)
            fd = child
        yield fd
    finally:
        os.close(fd)


def encode(stream, command, inputs):
    allowed = tuple(FORMATS) + (("BMP", "GIF", "TIFF") if command == "convert" else ())
    with Image.open(stream, formats=allowed) as source:
        if getattr(source, "is_animated", False) or getattr(source, "n_frames", 1) != 1:
            raise ValueError("Only single-frame images are supported.")
        target = source.format
        if command == "convert":
            target = inputs.get("format", "PNG").upper()
        elif command == "compress":
            target = "WEBP"
        if target == "WEBP" and not features.check("webp"):
            raise ValueError("Install a Pillow build with WebP support.")
        options = {}
        if target == "JPEG":
            options.update(quality=95, subsampling=0)
        if target == "WEBP":
            if command == "compress":
                options.update(quality=inputs.get("quality", 82), method=4)
            else:
                options.update(lossless=True)
        if command != "strip" and source.mode in ("RGB", "RGBA") and source.info.get("icc_profile"):
            options["icc_profile"] = source.info["icc_profile"]

        # Apply EXIF rotation before removing tags and resizing. Flatten alpha
        # onto white only for JPEG, which cannot represent transparent pixels.
        picture = ImageOps.exif_transpose(source)
        alpha = "A" in picture.getbands() or "transparency" in picture.info
        mode = "RGBA" if alpha else "RGB"
        if picture.mode != mode:
            picture = picture.convert(mode)
        picture.info.clear()
        if command == "resize":
            edge = inputs.get("edge", 1920)
            picture.thumbnail((edge, edge), Image.Resampling.LANCZOS)
        if target == "JPEG" and alpha:
            background = Image.new("RGB", picture.size, "white")
            background.paste(picture, mask=picture.getchannel("A"))
            picture = background
        output = io.BytesIO()
        picture.save(output, format=target, **options)
        return output.getbuffer(), FORMATS[target]


def save_copy(folder, stem, ext, data):
    # Only publish a filename after encoding succeeded. O_EXCL also protects
    # existing links and other extension runs racing for the same filename.
    for number in range(1, 1001):
        suffix = "" if number == 1 else f" ({number})"
        name = f"{stem}{suffix}.{ext}"
        try:
            dest = os.open(name, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600, dir_fd=folder)
        except FileExistsError:
            continue
        with os.fdopen(dest, "wb") as stream:
            stream.write(data)
        return name
    raise ValueError("No available copy name.")


def process(root, path, command, inputs):
    with parent_folder(root, path) as folder:
        fd = os.open(path.name, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK, dir_fd=folder)
        with os.fdopen(fd, "rb") as src:
            info = os.fstat(fd)
            if not stat.S_ISREG(info.st_mode) or info.st_size > 128 * 1024 * 1024:
                raise ValueError("Choose a regular image file up to 128 MiB.")
            data, ext = encode(src, command, inputs)
        return save_copy(folder, f"{path.stem}-{SUFFIX[command]}", ext, data)


def run(request):
    if not isinstance(request, dict) or request.get("version") != 1:
        raise ValueError("Unsupported Portiko protocol.")
    command = request.get("command")
    names = request.get("selection")
    base = request.get("directory")
    inputs = request.get("inputs", {})
    if not isinstance(command, str) or command not in SUFFIX or not isinstance(inputs, dict):
        raise ValueError("Invalid image command.")
    if not isinstance(base, str) or not os.path.isabs(base) or not isinstance(names, list) or not names:
        raise ValueError("Select one or more images.")
    for name in names:
        if not isinstance(name, str) or any(part in ("", ".", "..") for part in name.split("/")):
            raise ValueError("Use relative filenames from the current folder.")
    for field, maximum in (("edge", 16384), ("quality", 100)):
        if field in inputs and (type(inputs[field]) is not int or not 1 <= inputs[field] <= maximum):
            raise ValueError(f"Choose a value between 1 and {maximum} for {field}.")
    if inputs.get("format", "PNG") not in ("PNG", "JPEG", "WebP"):
        raise ValueError("Choose PNG, JPEG or WebP.")

    # Also bound decoder workspaces and encoded buffers for unusually large inputs.
    soft, hard = resource.getrlimit(resource.RLIMIT_AS)
    limit = 1536 * 1024 * 1024
    if soft == resource.RLIM_INFINITY or soft > limit:
        resource.setrlimit(resource.RLIMIT_AS, (limit, hard))

    root = os.open(base, FOLDER)
    try:
        for count, name in enumerate(names):
            try:
                saved = process(root, PurePosixPath(name), command, inputs)
            except Exception as exc:
                if isinstance(exc, (MemoryError, Image.DecompressionBombError, Image.DecompressionBombWarning)):
                    issue = "Image exceeds the 40 MP or memory limit."
                elif isinstance(exc, UnidentifiedImageError):
                    issue = "Unsupported or damaged image."
                else:
                    issue = str(exc) or "Could not process image."
                raise ValueError(f"{name}: {issue} ({count} of {len(names)} copies created)") from exc
    finally:
        os.close(root)
    print(f"Created {saved}" if len(names) == 1 else f"Created {len(names)} image copies")


if __name__ == "__main__":
    try:
        run(json.load(sys.stdin))
    except (ValueError, OSError) as error:
        sys.exit(str(error))
