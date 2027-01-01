import subprocess
from pathlib import Path

projectFolder = Path(__file__).resolve().parents[2]


def runGit(*arguments):
    result = subprocess.run(
        ["git", "--no-optional-locks", "-C", str(projectFolder), *arguments],
        capture_output=True, text=True, timeout=20, check=True)
    return result.stdout.strip()


def findCodeVersion():
    try:
        commit = runGit("rev-parse", "--short=12", "HEAD")
        changes = runGit("status", "--porcelain")
    except (OSError, subprocess.SubprocessError):
        return "unknown"
    return commit + "-dirty" if changes else commit


version = findCodeVersion()
flags = f"'-DCODE_VERSION=\"{version}\"'"
if version == "unknown":
    flags += " -DCODE_VERSION_UNKNOWN"    
print(flags)