#!/bin/sh

DOCKER="docker"
# Git repo url of Hyperion
GIT_REPO_URL="https://github.com/hyperion-project/hyperion.ng.git"
# GitHub Container Registry url
REGISTRY_URL="ghcr.io"
GHCR_USER="hyperion-project"
GHCR_PAT=""

# cmake build type
BUILD_TYPE="Release"
DISTRIBUTION="debian"
CODENAME="bookworm"
ARCHITECTURE="amd64"
# build packages (.deb .zip ...)
BUILD_PACKAGES=true
# packages string inserted to cmake cmd
PACKAGES=""
# platform string inserted to cmake cmd
BUILD_PLATFORM=""
#Run build with Qt6 or Qt5
BUILD_WITH_QT5=false
#Run build using GitHub code files
BUILD_LOCAL=false
#Build from scratch
BUILD_INCREMENTAL=false
#Verbose output
_VERBOSE=0
#Additional args
BUILD_ARGS=""

# Set base path to current directory
BASE_PATH=`pwd`;

printHelp() {
echo "########################################################
## Compile Hyperion in Docker
## Requires Docker: https://www.docker.com/
## Default: ${DISTRIBUTION}:${CODENAME}, ${ARCHITECTURE}, code from GitHub
## For all distributions, their images and architectures supported, see https://github.com/orgs/hyperion-project/packages
# More informations to docker containers available at: https://github.com/Hyperion-Project/hyperion.docker-ci
##
## Homepage: https://www.hyperion-project.org
## Forum: https://hyperion-project.org/forum/
########################################################
# Arguments:
# -h, --help          # Show help
# -n, --name          # Distribution codename, e.g. bookworm, trixie, jammy, noble, resolute; Note: for Fedora it is the version number
# -a, --architecture  # Output architecture, e.g. amd64, arm64, arm/v7, arm/v6
# -b, --type          # Release/Debug build
# -p, --packages      # Build packages with CPack
# --qt5               # Build with Qt5, otherwise build with Qt6
# -f, --platform      # cmake PLATFORM parameter, e.g. x11, amlogic-dev
# -l, --local         # Use local code
# -i, --incremental   # Incremental build
# -v, --verbose       # Verbose output
# -u, --gituser       # GitHub-user, default hyperion-project
# -t, --gitpat        # GitHub access token, in case requried for git user
# -- args             # Additional cmake arguments, e.g. -DHYPERION_LIGHT=ON"
}

log() {
    if [ $_VERBOSE -eq 1 ]; then
        echo "$@"
    fi
}

check_distribution() {
    image="$1"
    arch="$2"
    url="${REGISTRY_URL}/${GHCR_USER}/${image}:${CODENAME}"

    log "Check for distribution at: $url for architecture: $arch"

    # Authenticate to registry if credentials are set
    if [ -n "$GHCR_USER" ] && [ -n "$GHCR_PAT" ]; then
        if ! printf "%s" "$GHCR_PAT" | "$DOCKER" login "${REGISTRY_URL}" -u "${GHCR_USER}" --password-stdin >/dev/null 2>&1; then
            log "Warning: Docker login to ${REGISTRY_URL}/${GHCR_USER} failed."
        fi
    fi

    # Attempt the pull based on _VERBOSE setting
    if [ "${_VERBOSE:-0}" -eq 1 ]; then
        # Live progress output to terminal
        if "$DOCKER" pull --platform "$arch" "$url"; then
            return 0
        else
            log "Pull failed for: $url"
            return 1
        fi
    else
        # Silent pull, capture output for failure log
        if pull_output=$("$DOCKER" pull --platform "$arch" "$url" 2>&1); then
            return 0
        else
            log "Pull failed: $pull_output"
            return 1
        fi
    fi
}

set -e

# This script should run as a regular host user on multi-user systems, not as root
# or through sudo. On root-only systems (e.g. LibreELEC) where no regular
# non-root user exists, running as root is allowed.
has_regular_user() {
    [ -r /etc/passwd ] && awk -F: '$3 >= 1000 && $3 < 65534 && $7 !~ /(nologin|false)$/ { found=1; exit } END { exit !found }' /etc/passwd
}

if [ "$(id -u)" -eq 0 ]; then
    if [ -n "${SUDO_USER:-}" ] && [ "${SUDO_USER}" != "root" ]; then
        echo "Error: do not run this script with sudo." >&2
        echo "Run it as your normal user, who must have access to the Docker daemon." >&2
        exit 1
    elif has_regular_user; then
        echo "Error: do not run this script as root or with sudo." >&2
        echo "Run it as your normal user, who must have access to the Docker daemon." >&2
        exit 1
    fi
fi

# Do not silently escalate Docker commands. Configure Docker group access instead.
if ! "$DOCKER" info >/dev/null 2>&1; then
    echo "Error: cannot access the Docker daemon as user '$(id -un)'." >&2
    echo "Ensure Docker is running and your user has access to /var/run/docker.sock." >&2
    echo "If you use the docker group, log out and back in after joining it." >&2
    exit 1
fi

echo "Compile Hyperion using Docker"

# Parse arguments
while [ "$#" -gt 0 ]; do
    case "$1" in
        -a|--architecture)
            ARCHITECTURE=$(echo "$2" | tr '[:upper:]' '[:lower:]')
            shift 2
            ;;
        -n|--name)
            CODENAME=$(echo "$2" | tr '[:upper:]' '[:lower:]')
            shift 2
            ;;
        -b|--type)
            BUILD_TYPE="$2"
            shift 2
            ;;
        -p|--packages)
            BUILD_PACKAGES="$2"
            shift 2
            ;;
        -f|--platform)
            BUILD_PLATFORM="$2"
            shift 2
            ;;
        --qt5)
            BUILD_WITH_QT5=true
            shift
            ;;
        -l|--local)
            BUILD_LOCAL=true
            shift
            ;;
        -i|--incremental)
            BUILD_INCREMENTAL=true
            shift
            ;;
        -u|--gituser)
            GHCR_USER="$2"
            shift 2
            ;;
        -t|--gitpat)
            GHCR_PAT="$2"
            shift 2
            ;;            
        -v|--verbose)
            _VERBOSE=1
            shift
            ;;
        -h|--help)
            printHelp
            exit 0
            ;;
        --)
            shift
            BUILD_ARGS="$@"
            break
            ;;
        *)
            BUILD_ARGS="$@"
            break
            ;;
    esac
done

# Determine cmake parameters
if [ "${BUILD_PACKAGES}" = "true" ]; then
    PACKAGES="--target package"
fi

if [ -n "${BUILD_PLATFORM}" ]; then
    PLATFORM="-DPLATFORM=${BUILD_PLATFORM}"
fi

PLATFORM_ARCHITECTURE="linux/${ARCHITECTURE}"

QTVERSION="5"
if [ "${BUILD_WITH_QT5}" = "false" ]; then
    QTVERSION="6"
    CODENAME="${CODENAME}-qt6"
fi

echo "---> Evaluate distribution for codename:${CODENAME} on platform architecture ${PLATFORM_ARCHITECTURE}"
DISTRIBUTION="debian"
if ! check_distribution ${DISTRIBUTION} ${PLATFORM_ARCHITECTURE}; then
    DISTRIBUTION="ubuntu"
    if ! check_distribution ${DISTRIBUTION} ${PLATFORM_ARCHITECTURE}; then
        DISTRIBUTION="fedora"
        if ! check_distribution ${DISTRIBUTION} ${PLATFORM_ARCHITECTURE}; then
            echo "No docker image found for ${CODENAME} on ${PLATFORM_ARCHITECTURE}"
            exit 1
        fi
    fi
fi

echo "---> Build with -> Distribution: ${DISTRIBUTION}, Codename: ${CODENAME}, Architecture: ${ARCHITECTURE}, Type: ${BUILD_TYPE}, Platform: ${BUILD_PLATFORM}, QT Version: ${QTVERSION}, Build Packages: ${BUILD_PACKAGES}, Build local: ${BUILD_LOCAL}, Build incremental: ${BUILD_INCREMENTAL}"

CURRENT_ARCHITECTURE=$(uname -m)

# Multiarch detection
if [ "${CURRENT_ARCHITECTURE}" = "aarch64" ]; then
    CURRENT_ARCHITECTURE="arm64"
    USER_ARCHITECTURE=$CURRENT_ARCHITECTURE
    IS_V7L=$(grep v7l /proc/$$/maps | head -n1 | wc -l)
    if [ $IS_V7L -ne 0 ]; then
        USER_ARCHITECTURE="arm/v7"
    else
       IS_V6L=$(grep v6l /proc/$$/maps | head -n1 | wc -l)
       if [ $IS_V6L -ne 0 ]; then
           USER_ARCHITECTURE="arm/v6"
       fi
    fi
    if [ "$CURRENT_ARCHITECTURE" != "$USER_ARCHITECTURE" ]; then
        log "Identified user space current architecture: $USER_ARCHITECTURE"
        CURRENT_ARCHITECTURE=$USER_ARCHITECTURE
    fi
else
    CURRENT_ARCHITECTURE=$(echo "${CURRENT_ARCHITECTURE}" | sed 's/x86_/amd/g')
fi

log "Identified kernel current architecture: $CURRENT_ARCHITECTURE"

if [ "$ARCHITECTURE" != "$CURRENT_ARCHITECTURE" ]; then
    echo "---> Build is not for the same architecture, enable emulation for ${PLATFORM_ARCHITECTURE}"
    ENTRYPOINT_OPTION="--entrypoint /usr/bin/qemu-static"
    if [ "$CURRENT_ARCHITECTURE" != "amd64" ]; then
        echo "---> Emulation builds can only run on linux/amd64, current: ${CURRENT_ARCHITECTURE}"
        exit 1
    fi
else
    log "Build natively for platform architecture: ${PLATFORM_ARCHITECTURE}"
    ENTRYPOINT_OPTION="--entrypoint="
fi

log "---> BASE_PATH  = ${BASE_PATH}"
CODE_PATH=${BASE_PATH}

# Clone source if not local
if [ "${BUILD_LOCAL}" = "false" ]; then
    CODE_PATH="${CODE_PATH}/hyperion/"
    echo "---> Downloading Hyperion source code from ${GIT_REPO_URL}"
    rm -rf -- "${CODE_PATH}"
    git clone --recursive --depth 1 -q ${GIT_REPO_URL} ${CODE_PATH} || { echo "---> Failed to download Hyperion source code! Abort"; exit 1; }
fi

log "---> CODE_PATH  = ${CODE_PATH}"
ARCHITECTURE_PATH=$(echo "${ARCHITECTURE}" | sed 's,/,_,g')
BUILD_DIR="build-${CODENAME}-${ARCHITECTURE_PATH}"
BUILD_PATH="${CODE_PATH}/${BUILD_DIR}"
DEPLOY_DIR="deploy/${CODENAME}/${ARCHITECTURE}"
DEPLOY_PATH="${CODE_PATH}/${DEPLOY_DIR}"

log "---> BUILD_DIR  = ${BUILD_DIR}"
log "---> BUILD_PATH = ${BUILD_PATH}"
log "---> DEPLOY_DIR = ${DEPLOY_DIR}"
log "---> DEPLOY_PATH = ${DEPLOY_PATH}"

# Detect output from earlier builds that may have been run with sudo.
# Check existing output directories (including their contents) before any
# cleanup or build operation, so permission problems are reported clearly.
CURRENT_UID=$(id -u)
CURRENT_USER=$(id -un)
check_output_ownership() {
    output_path="$1"

    if [ "$CURRENT_UID" -eq 0 ]; then
        return 0
    fi

    if [ -e "$output_path" ]; then
        if ! foreign_path=$(find "$output_path" -xdev ! -uid "$CURRENT_UID" -print -quit); then
            echo "Error: cannot inspect build output permissions in '${output_path}'." >&2
            echo "Check that your user can read and access this directory." >&2
            exit 1
        fi
        if [ -n "$foreign_path" ]; then
            foreign_owner=$(stat -c '%U:%G' "$foreign_path" 2>/dev/null || echo "unknown owner")
            echo "Error: build output contains files not owned by user '${CURRENT_USER}':" >&2
            echo "       ${foreign_path} (owner: ${foreign_owner})" >&2
            echo "This commonly happens when a previous build was run with sudo." >&2
            echo "Repair ownership, for example, with:" >&2
            echo "  sudo chown -R ${CURRENT_USER}:$(id -gn) '${output_path}'" >&2
            echo "Then run this script again as your normal user (without sudo)." >&2
            exit 1
        fi
    fi
}

check_output_ownership "${BUILD_PATH}"
check_output_ownership "${CODE_PATH}/deploy"

# An incremental build requires an existing CMake build tree. In particular,
# the first build (or a build directory that was cleaned manually) has no
# CMakeCache.txt, so automatically fall back to a clean configure/build.
if [ "${BUILD_INCREMENTAL}" = "true" ] && [ ! -f "${BUILD_PATH}/CMakeCache.txt" ]; then
    echo "---> No CMake cache found in '${BUILD_PATH}'."
    echo "---> Disabling incremental mode and starting a clean build instead."
    BUILD_INCREMENTAL=false
fi

# Cleanup deploy folder
rm -rf -- "${DEPLOY_PATH}"
mkdir -p -- "${DEPLOY_PATH}"

# Cleanup build folder if not incremental
if [ "${BUILD_INCREMENTAL}" != "true" ]; then
    rm -rf -- "${BUILD_PATH}"
    CMAKE_CMD="cmake -G Ninja -DCMAKE_BUILD_TYPE=${BUILD_TYPE} ${PLATFORM} ${BUILD_ARGS} .."
else
    echo "---> Incremental build, keep existing build folder: ${BUILD_PATH}"
    CMAKE_CMD="true"
fi
mkdir -p -- "${BUILD_PATH}"

NPROC=$(grep -c ^processor /proc/cpuinfo 2>/dev/null || echo 1)
echo "---> Compiling Hyperion from source code at ${CODE_PATH} using ${NPROC} CPU cores"

if "$DOCKER" run --rm --user "$(id -u):$(id -g)" \
    --platform="${PLATFORM_ARCHITECTURE}" \
    ${ENTRYPOINT_OPTION} \
    -v "${DEPLOY_PATH}:/deploy" \
    -v "${CODE_PATH}/:/source:rw" \
    -e LANG="C.UTF-8" \
    -e LC_ALL="C.UTF-8" \
    -e HOME="/tmp" \
    "${REGISTRY_URL}/${GHCR_USER}/${DISTRIBUTION}:${CODENAME}" \
    /bin/bash -c "set -e; \
        mkdir -p /source/${BUILD_DIR} && cd /source/${BUILD_DIR}; \
        ${CMAKE_CMD} || exit 2; \
        cmake --build . ${PACKAGES} -- -j ${NPROC} || exit 3"; then
    DOCKERRC=0
else
    DOCKERRC=$?
fi

if [ "$DOCKERRC" -eq 0 ]; then
    if [ "$BUILD_LOCAL" = "true" ]; then
        echo "---> Find compiled binaries in: ${BUILD_PATH}/bin"
    fi

    if [ "$BUILD_PACKAGES" = "true" ]; then
        echo "---> Copying packages to host folder: ${DEPLOY_PATH}"
        
        # Safely copy matching packages if they exist
        for pkg in "${BUILD_PATH}"/Hyperion-*; do
            if [ -e "$pkg" ]; then
                cp -R -- "$pkg" "${DEPLOY_PATH}/"
            fi
        done

        echo "---> Find deployment packages in: ${DEPLOY_PATH}"
    fi
else
    echo "---> Hyperion compilation failed with exit code [${DOCKERRC}]! Abort"
fi

echo "---> Script finished [${DOCKERRC}]"
exit "$DOCKERRC"
