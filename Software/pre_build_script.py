Import("env")
import json
import os
import re
import socket

def get_local_ip():
    try:
        # Create a socket connection to an external server (doesn't actually connect)
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.connect(("8.8.8.8", 80))
        local_ip = s.getsockname()[0]
        s.close()
        return local_ip
    except Exception as e:
        print(f"Error getting local IP: {e}")
        return None

# Function to check if SW_VERSION is already in CPPDEFINES
def get_build_flag_value(flag_name):
    # Check if BUILD_FLAGS is defined in the environment
    try:
        build_flags = env.ParseFlags(env['BUILD_FLAGS'])
        all_defines = build_flags.get('CPPDEFINES', [])

        for define in all_defines:
            # Handle both list and tuple types (PlatformIO can use either)
            if isinstance(define, (list, tuple)) and len(define) >= 2 and define[0] == flag_name:
                print(f"Found Build Flag {flag_name} = {define[1]}")
                return define[1]

        print(f"Found Build Flag {flag_name} = None")
        return None
    except KeyError:
        return None

# Function to check if a flag is defined (with or without value)
def is_build_flag_defined(flag_name):
    try:
        build_flags = env.ParseFlags(env['BUILD_FLAGS'])
        all_defines = build_flags.get('CPPDEFINES', [])
        for define in all_defines:
            if isinstance(define, list) and define[0] == flag_name:
                return True
            elif define == flag_name:
                return True
        return False
    except KeyError:
        return False

# Helper to remove a -D flag from BUILD_FLAGS
def remove_build_flag_define(flag_name):
    """Remove a -D FLAG=value or -D FLAG from BUILD_FLAGS"""
    build_flags = env.get('BUILD_FLAGS', [])
    new_flags = []
    for flag in build_flags:
        if isinstance(flag, str):
            # Match -D FLAG=... or -DFLAG=... patterns
            if not re.match(rf'^-D\s*{flag_name}(=|$)', flag):
                new_flags.append(flag)
            else:
                print(f"Removing build flag: {flag}")
        else:
            new_flags.append(flag)
    env.Replace(BUILD_FLAGS=new_flags)

# Replace "localhost" with the local IP address in all BUILD_FLAGS
def replace_localhost_in_flags():
    local_ip = get_local_ip()
    if not local_ip:
        print("No local IP found, skipping localhost replacement")
        return

    build_flags = env.get('BUILD_FLAGS', [])
    new_flags = []
    replacements = []

    for flag in build_flags:
        if isinstance(flag, str) and 'localhost' in flag:
            new_flag = flag.replace('localhost', local_ip)
            replacements.append((flag, new_flag))
            new_flags.append(new_flag)
        else:
            new_flags.append(flag)

    if replacements:
        print(f"\nLocalhost -> {local_ip}")
        print(f"{'Key':<20}{'Old':<25}{'New'}")
        print("-" * 65)
        for orig, repl in replacements:
            # Parse key and values from "-D KEY=VALUE" format
            if '=' in orig:
                key = orig.split('=')[0].replace('-D ', '').strip()
                old_val = orig.split('=', 1)[1].strip('"')
                new_val = repl.split('=', 1)[1].strip('"')
            else:
                key, old_val, new_val = orig, orig, repl
            print(f"{key:<20}{old_val:<25}{new_val}")
        print()

    env.Replace(BUILD_FLAGS=new_flags)


# Embed data/http/index.html into a PROGMEM header for the HTTP server.
# Runs before every build (pre script), so the header is always fresh.
# The header is generated (gitignored); edit data/http/index.html instead.
def generate_root_page_header(project_dir):
    src = os.path.join(project_dir, 'data', 'http', 'index.html')
    out_dir = os.path.join(project_dir, 'src', 'services', 'generated')
    out = os.path.join(out_dir, 'root_page_html.h')

    with open(src, 'r', encoding='utf-8', newline='') as f:
        # Normalize line endings so Windows checkouts (autocrlf) embed
        # identical content to Linux/CI builds.
        html = f.read().replace('\r\n', '\n')

    if ')html"' in html:
        raise SystemExit(
            f"ERROR: {src} contains the raw-string delimiter )html\" "
            "which cannot be embedded. Remove it from the HTML.")

    content = (
        "// AUTO-GENERATED from data/http/index.html by pre_build_script.py.\n"
        "// Do not edit: changes are overwritten on the next build.\n"
        "#ifndef ROOT_PAGE_HTML_H\n"
        "#define ROOT_PAGE_HTML_H\n"
        "\n"
        "#include <pgmspace.h>\n"
        "\n"
        'static const char ROOT_PAGE[] PROGMEM = R"html(' + html + ')html";\n'
        "\n"
        "#endif  // ROOT_PAGE_HTML_H\n"
    )

    # Only write when changed so unchanged HTML doesn't trigger recompiles.
    existing = None
    if os.path.exists(out):
        with open(out, 'r', encoding='utf-8', newline='') as f:
            existing = f.read()
    if existing != content:
        os.makedirs(out_dir, exist_ok=True)
        with open(out, 'w', encoding='utf-8', newline='') as f:
            f.write(content)
        print(f"Generated {out} from {src} ({len(html)} bytes of HTML)")
    else:
        print("root_page_html.h is up to date")


# Embed data/http/openapi.json into a PROGMEM header for the HTTP server.
# Same pattern as the root page: the JSON file is the source of truth
# (pretty-printed for readability); it is validated and minified here so
# the served spec stays compact. Edit data/http/openapi.json, not the header.
def generate_openapi_header(project_dir):
    src = os.path.join(project_dir, 'data', 'http', 'openapi.json')
    out_dir = os.path.join(project_dir, 'src', 'services', 'generated')
    out = os.path.join(out_dir, 'openapi_spec_json.h')

    with open(src, 'r', encoding='utf-8', newline='') as f:
        # Parse to fail the build on malformed JSON, then re-emit minified
        # (and line-ending independent) for the PROGMEM payload.
        spec = json.load(f)
    payload = json.dumps(spec, separators=(',', ':'), ensure_ascii=True)

    if ')json"' in payload:
        raise SystemExit(
            f"ERROR: {src} contains the raw-string delimiter )json\\\" "
            "which cannot be embedded. Remove it from the JSON.")

    content = (
        "// AUTO-GENERATED from data/http/openapi.json by pre_build_script.py.\n"
        "// Do not edit: changes are overwritten on the next build.\n"
        "#ifndef OPENAPI_SPEC_JSON_H\n"
        "#define OPENAPI_SPEC_JSON_H\n"
        "\n"
        "#include <pgmspace.h>\n"
        "\n"
        'static const char OPENAPI_SPEC[] PROGMEM = R"json(' + payload + ')json";\n'
        "\n"
        "#endif  // OPENAPI_SPEC_JSON_H\n"
    )

    # Only write when changed so an unchanged spec doesn't trigger recompiles.
    existing = None
    if os.path.exists(out):
        with open(out, 'r', encoding='utf-8', newline='') as f:
            existing = f.read()
    if existing != content:
        os.makedirs(out_dir, exist_ok=True)
        with open(out, 'w', encoding='utf-8', newline='') as f:
            f.write(content)
        print(f"Generated {out} from {src} ({len(payload)} bytes of JSON)")
    else:
        print("openapi_spec_json.h is up to date")


generate_root_page_header(env['PROJECT_DIR'])
generate_openapi_header(env['PROJECT_DIR'])


# Handle SW_VERSION
swVersion = get_build_flag_value('SW_VERSION')

if not swVersion:
    # SW_VERSION not already defined, check environment variable or GITHUB_ENV
    swVersion = os.getenv('SW_VERSION')
    if not swVersion:
        env_file = os.getenv('GITHUB_ENV')
        if env_file:
            with open(env_file, 'r') as f:
                for line in f:
                    if line.startswith('SW_VERSION='):
                        swVersion = line.split('=')[1].strip()
                        print(f"Found SW_VERSION in {env_file} = {swVersion}")
                        break

    env.Append(CPPDEFINES=('SW_VERSION', swVersion))
    print(f"SW_VERSION is now {swVersion}")
else:
    print(f"SW_VERSION already defined as {swVersion}")

print(f"SW_VERSION is {swVersion}")


# Replace localhost with local IP (only for VERSIONDEV builds)
if is_build_flag_defined('VERSIONDEV'):
    print("VERSIONDEV is defined")

    # Print detected local IP
    local_ip = get_local_ip()
    print(f"Detected local IP: {local_ip}")

    # Replace localhost with local IP in all flags
    replace_localhost_in_flags()

    # Print final BUILD_FLAGS to verify
    print(f"Final BUILD_FLAGS: {env['BUILD_FLAGS']}")
else:
    print("VERSIONDEV is not defined")
