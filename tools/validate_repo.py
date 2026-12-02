from pathlib import Path
import re
import sys


ROOT = Path(__file__).resolve().parents[1]

SKIP_DIRECTORIES = {
    ".git",
    ".pytest_cache",
    "build",
    "coverage",
    "Debug",
    "out",
    "Release",
}

FORBIDDEN_VENDOR_REFERENCE_PATH_TOKENS = (
    "c2000ware_motorcontrol_sdk",
    "universal_motorcontrol_lab",
    "universal_motorcontrol_syscfg",
)


REQUIRED_FILES = [
    "README.md",
    "AGENTS.md",
    ".gitignore",
    ".gitattributes",
    ".github/CODEOWNERS",
    ".github/PULL_REQUEST_TEMPLATE.md",
    ".github/workflows/validate.yml",
    "ai_context/project-memory.md",
    "ai_context/module-registry.md",
    "ai_context/compatibility-matrix.md",
    "templates/module.yaml",
    "templates/integrated-drive-module.yaml",
    "templates/kit.yaml",
    "templates/integrated-drive-kit.yaml",
    "templates/interface.yaml",
    "templates/verification-checklist.md",
]


REQUIRED_STANDARDS = [
    "overview.md",
    "requirements.md",
    "naming.md",
    "module-lifecycle.md",
    "hardware-revision.md",
    "interface-versioning.md",
    "compatibility.md",
    "safety.md",
    "fault-handling.md",
    "power-up-shutdown.md",
    "hardware-design.md",
    "connector-policy.md",
    "thermal-design.md",
    "mechanical.md",
    "firmware-layering.md",
    "firmware-coding.md",
    "firmware-build-release.md",
    "calibration.md",
    "parameter-management.md",
    "verification.md",
    "verification-levels.md",
    "manufacturing.md",
    "bom-policy.md",
    "traceability.md",
    "design-review.md",
    "change-control.md",
    "risk-analysis.md",
    "test-data.md",
    "toolchain.md",
    "ci-validation.md",
    "release.md",
    "git-workflow.md",
    "github-enterprise-governance.md",
    "pr-review.md",
    "agent-workflow.md",
    "deprecation-eol.md",
]


TOKEN_CHECKS = {
    "templates/module.yaml": [
        "id:",
        "type:",
        "hardware_rev:",
        "status:",
        "interfaces:",
        "protection:",
        "verification:",
    ],
    "templates/kit.yaml": [
        "id:",
        "modules:",
        "firmware:",
        "compatibility_status:",
        "verification:",
        "unsupported_cases:",
    ],
    "templates/integrated-drive-kit.yaml": [
        "id:",
        "architecture: integrated_drive_kit",
        "integrated_drive:",
        "compatibility_status:",
        "verification:",
        "unsupported_cases:",
    ],
    "templates/interface.yaml": [
        "id:",
        "type:",
        "version:",
        "signals:",
        "direction:",
        "required:",
    ],
    "templates/integrated-drive-module.yaml": [
        "id:",
        "type: integrated_drive",
        "architecture:",
        "bus_current_a:",
        "phase_current_a:",
        "continuous_rms:",
        "external_interfaces:",
    ],
    "AGENTS.md": [
        "Do not commit directly to `main`",
        "Do not mark an unverified combination as `supported`",
        "Do not merge PRs that affect safety",
    ],
    ".github/PULL_REQUEST_TEMPLATE.md": [
        "Compatibility Impact",
        "Safety / Protection Impact",
        "Main Branch Merge Gate",
    ],
}


SENSITIVE_PATTERNS = [
    re.compile(r"-----BEGIN (RSA |EC |OPENSSH |)PRIVATE KEY-----"),
    re.compile(r"(?i)\b(api[_-]?key|secret|password)\s*[:=]\s*['\"][^'\"]{8,}['\"]"),
]


LOCAL_PATH_PATTERN = re.compile(r"[A-Za-z]:\\[^\s)`]+")


def fail(message: str, errors: list[str]) -> None:
    errors.append(message)


def read_text(path: Path) -> str:
    return path.read_text(encoding="utf-8")


def check_required_files(errors: list[str]) -> None:
    for rel in REQUIRED_FILES:
        if not (ROOT / rel).is_file():
            fail(f"missing required file: {rel}", errors)
    for rel in REQUIRED_STANDARDS:
        if not (ROOT / "standards" / rel).is_file():
            fail(f"missing standard: standards/{rel}", errors)
    if not (ROOT / "modules" / "integrated-drives" / "README.md").is_file():
        fail("missing integrated-drive module directory README", errors)


def check_tokens(errors: list[str]) -> None:
    for rel, tokens in TOKEN_CHECKS.items():
        path = ROOT / rel
        if not path.is_file():
            continue
        text = read_text(path)
        for token in tokens:
            if token not in text:
                fail(f"{rel} missing required token: {token}", errors)


def iter_text_files():
    for path in ROOT.rglob("*"):
        if any(part in SKIP_DIRECTORIES for part in path.parts):
            continue
        if not path.is_file():
            continue
        if path.suffix.lower() in {".md", ".yaml", ".yml", ".json", ".py", ".txt", ".gitignore", ".gitattributes"} or path.name in {"CODEOWNERS"}:
            yield path


def check_sensitive_content(errors: list[str]) -> None:
    for path in iter_text_files():
        text = read_text(path)
        rel = path.relative_to(ROOT).as_posix()
        for pattern in SENSITIVE_PATTERNS:
            if pattern.search(text):
                fail(f"possible sensitive content in {rel}", errors)


def check_local_paths(errors: list[str]) -> None:
    allowed = {"tools/validate_repo.py"}
    for path in iter_text_files():
        rel = path.relative_to(ROOT).as_posix()
        if rel in allowed:
            continue
        text = read_text(path)
        if LOCAL_PATH_PATTERN.search(text):
            fail(f"local absolute path found in {rel}", errors)


def check_forbidden_vendor_reference_imports(errors: list[str]) -> None:
    reported_paths: set[str] = set()

    for path in ROOT.rglob("*"):
        if any(part in SKIP_DIRECTORIES for part in path.parts):
            continue

        rel_parts = path.relative_to(ROOT).parts
        for index, part in enumerate(rel_parts):
            if any(token in part.lower() for token in FORBIDDEN_VENDOR_REFERENCE_PATH_TOKENS):
                blocked_path = Path(*rel_parts[: index + 1]).as_posix()
                if blocked_path not in reported_paths:
                    fail(
                        "vendor reference SDK or lab import is prohibited: "
                        f"{blocked_path}",
                        errors,
                    )
                    reported_paths.add(blocked_path)
                break


def main() -> int:
    errors: list[str] = []
    check_required_files(errors)
    check_tokens(errors)
    check_sensitive_content(errors)
    check_local_paths(errors)
    check_forbidden_vendor_reference_imports(errors)

    if errors:
        print("Repository validation failed:")
        for error in errors:
            print(f"- {error}")
        return 1

    print("Repository validation passed.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
