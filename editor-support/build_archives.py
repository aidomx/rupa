from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile


ROOT = Path(__file__).resolve().parent


def build_archive(package: str) -> None:
    source = ROOT / package
    archive = ROOT / f"{package}.zip"
    with ZipFile(archive, "w", ZIP_DEFLATED) as output:
        for path in sorted(source.rglob("*")):
            if path.is_file():
                output.write(path, path.relative_to(source))


if __name__ == "__main__":
    for package in ("vscode", "vim_nvim"):
        build_archive(package)
