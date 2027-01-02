"""Plan a testing deployment and restore its prebuilt packages on the publisher."""

import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import tomllib
from urllib.request import Request, urlopen


env = os.environ
request_dir = Path("downloads-request")
platforms = ("linux", "macos", "windows")


def package_for(platform):
    return Path(env[f"A3D_{platform.upper()}_RELEASE"])


def complete(platform):
    package = package_for(platform)
    demo = package / "demos/janus"
    executable = demo / ("janus.exe" if platform == "windows" else "janus")
    try:
        with (package / "manifest.toml").open("rb") as stream:
            manifest = tomllib.load(stream)
        return (
            manifest["target"]["platform"] == platform
            and manifest["build"]["type"] == "release"
            and manifest["build"]["number"] == int(env["CI_PIPELINE_IID"])
            and manifest["source"]["commit"] == env["CI_COMMIT_SHA"]
            and executable.is_file()
            and executable.stat().st_size > 0
            and any((demo / "data").iterdir())
        )
    except (FileNotFoundError, NotADirectoryError, KeyError, tomllib.TOMLDecodeError):
        return False


def plan():
    # GitLab downloads the available release artifacts and their dotenv reports.
    # Forward only the IDs. The native runners never need one another's packages.
    request_dir.mkdir()
    for platform in platforms:
        job = env.get(f"A3D_{platform.upper()}_RELEASE_JOB", "")
        if job.isdecimal() and complete(platform):
            print(f"Reusing {platform} release from job {job}")
            (request_dir / platform).write_text(job)
        else:
            print(f"Requesting a fresh {platform} release")
    (request_dir / "request").write_text(env["CI_JOB_NAME"])


def restore(platform, job):
    # Retrieve this exact job, even when a newer pipeline exists on testing.
    if not job.isdecimal():
        raise SystemExit(f"Invalid {platform} release job ID")
    print(f"Restoring {platform} release from job {job}")
    url = f"{env['CI_API_V4_URL']}/projects/{env['CI_PROJECT_ID']}/jobs/{job}/artifacts"
    request = Request(url)
    request.add_unredirected_header("JOB-TOKEN", env["CI_JOB_TOKEN"])
    with tempfile.NamedTemporaryFile(suffix=".zip") as archive:
        with urlopen(request, timeout=120) as response:
            shutil.copyfileobj(response, archive)
        archive.flush()
        # Preserve executable modes and symlinks when unpacking the native package.
        subprocess.run(["unzip", "-q", archive.name, f"{package_for(platform)}/*"], check=True)


def prepare():
    destination = env["CI_ENVIRONMENT_NAME"].split("/")[-1]
    expected = f"website-downloads-publish-testing-{destination}"
    if (request_dir / "request").read_text() != expected:
        raise SystemExit("Downloads request does not match the deployment destination")

    for platform in platforms:
        marker = request_dir / platform
        if marker.is_file():
            restore(platform, marker.read_text())
        if not complete(platform):
            raise SystemExit(f"Missing or mismatched {platform} release for this pipeline")


if __name__ == "__main__":
    if env["CI_COMMIT_BRANCH"] != "testing":
        raise SystemExit("Expected the testing branch")
    if sys.argv[1:] == ["plan"]:
        plan()
    elif sys.argv[1:] == ["prepare"]:
        prepare()
    else:
        raise SystemExit("Expected plan or prepare")
