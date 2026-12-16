# Source this file before building PSP projects/plugins:
#   source ./env.sh

_PSP_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]:-$0}")" && pwd)"

export PSPDEV="${_PSP_ROOT}/pspdev"
export PSPSDK="${PSPDEV}/psp/sdk"
export CMAKE_ROOT="${_PSP_ROOT}/deps/root/usr/share/cmake-4.2"

case ":${PATH}:" in
  *":${PSPDEV}/bin:"*) ;;
  *) export PATH="${PSPDEV}/bin:${_PSP_ROOT}/deps/root/usr/bin:${PATH}" ;;
esac

case ":${LD_LIBRARY_PATH:-}:" in
  *":${_PSP_ROOT}/deps/root/usr/lib/x86_64-linux-gnu:"*) ;;
  *) export LD_LIBRARY_PATH="${_PSP_ROOT}/deps/root/usr/lib/x86_64-linux-gnu${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}" ;;
esac

unset _PSP_ROOT
