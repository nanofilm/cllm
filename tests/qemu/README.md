# Boot test report (issue #21)

Environment for all runs below: Debian GNU/Linux 12 (bookworm), Linux 6.1.190+ x86_64, gcc 12.2.0 (Debian 12.2.0-14+deb12u1), Intel Xeon CPU. `/dev/kvm` is absent, so QEMU ran with TCG acceleration. VirtualBox, VMware, Hyper-V and physical x86 hardware were not available in this environment.

Build and host tests first:

```text
$ make
[SUCCESS] Build completed successfully!
[INFO] Kernel binary: .../build/kernel.bin
[INFO] Binary size: 60K

$ make test
Allocator unit tests: 8 passed, 0 failed
snprintf unit tests: 37 passed, 0 failed (64-bit and 32-bit)
String tests passed (6 fixed, 5000 randomized) (64-bit and 32-bit)
HTTP parser unit tests: 12 passed, 0 failed
Host tests passed.
```

## Results

| Host OS | Hypervisor / version | Boots | `/health` answers | Notes |
|---|---|---|---|---|
| Debian 12 (bookworm) | QEMU 7.2.22 (`1:7.2+dfsg-7+deb12u18+b3`, `qemu-system-i386`) | Yes | `HTTP/1.1 200 OK`, `{"status": "ok"}` | `make run`, `make smoke-test`, `python3 tests/integration/http_smoke.py` all pass |
| Debian 12 (bookworm) | QEMU 5.2.0 (`1:5.2+dfsg-11+deb11u3`, bullseye packages extracted to /tmp) | Yes | `HTTP/1.1 200 OK`, `{"status": "ok"}` | `make smoke-test` passes; `make run` with `QEMU=` override answers `/health` |
| Debian 12 (bookworm) | QEMU 7.2.22, GRUB BIOS ISO from `scripts/make-iso.sh` (grub-mkrescue 2.06) | Yes | `HTTP/1.1 200 OK`, `{"status": "ok"}` | Booted with `-cdrom build/cllm.iso`, e1000 NIC, host port 18080 forwarded |
| Debian 12 (bookworm) | VirtualBox / VMware / Hyper-V | Not tested | Not tested | Not installed on this host |
| Debian 12 (bookworm) | Real x86 hardware / USB stick | Not tested | Not tested | No physical machine available |

### QEMU 7.2.22 detail

```text
$ qemu-system-i386 --version
QEMU emulator version 7.2.22 (Debian 1:7.2+dfsg-7+deb12u18+b3)

$ make run                      # background, then:
$ curl -i http://localhost:8080/health
HTTP/1.1 200 OK
Content-Type: application/json
Content-Length: 16

{"status": "ok"}

$ make smoke-test
Checking boot milestones...
  [OK]   KERNEL: CLLM unikernel booting
  [OK]   MEMORY: Memory management system initialized
  [OK]   VGA: VGA hardware initialized
  [OK]   TERMINAL: Terminal initialized
  [OK]   network_init: Network initialization complete
  [OK]   KERNEL: Self-tests passed
  [OK]   KERNEL: Entering network loop
Smoke test PASSED.

$ python3 tests/integration/http_smoke.py
GET http://127.0.0.1:57095/health -> 200: {"status": "ok"}
POST http://127.0.0.1:57095/v1/completions -> 200: {"id":"cmpl-0000000000000001",...
POST http://127.0.0.1:57095/v1/chat/completions -> 200: {"id":"chatcmpl-0000000000000002",...
GET http://127.0.0.1:57095/v1/models -> 200: {"object":"list","data":[{"id":"embedded-llama",...}]}
PASSED: HTTP smoke test
```

Serial log excerpt from `make run` (e1000 init and network loop):

```text
network_init: Starting network initialization
network_init: Enumerating PCI devices
pci_enumerate_devices: Found PCI devices
network_init: PCI enumeration complete
network_init: Initializing e1000 driver
e1000_init: Looking for e1000 device
e1000_init: Found e1000 device
e1000_init: Enabled PCI bus mastering
e1000_init: Device base address
e1000_init: Performing software reset
e1000_init: Waiting for reset to complete
e1000_init: Initializing descriptor rings
e1000_init: Enabling receiver and transmitter
e1000_init: Setting link up
e1000_init: Initialization complete
network_init: Network initialization complete
KERNEL: Network initialized
API v1: Initialized
KERNEL: Self-tests passed
KERNEL: Entering network loop
network_loop: Entering polling loop
NET: rx packet 1 ethertype=0806 len=60
NET: rx packet 2 ethertype=0800 len=60
NET: rx packet 3 ethertype=0800 len=60
NET: rx packet 4 ethertype=0800 len=138
```

### QEMU 5.2.0 detail

```text
$ LD_LIBRARY_PATH=/tmp/opencode/qemu5/root/usr/lib/x86_64-linux-gnu \
    /tmp/opencode/qemu5/root/usr/bin/qemu-system-i386 --version
QEMU emulator version 5.2.0 (Debian 1:5.2+dfsg-11+deb11u3)

$ QEMU=/tmp/opencode/qemu5/root/usr/bin/qemu-system-i386 make smoke-test
  [OK]   KERNEL: CLLM unikernel booting
  ... (all 7 milestones)
Smoke test PASSED.

$ QEMU=/tmp/opencode/qemu5/root/usr/bin/qemu-system-i386 make run
$ curl -i http://localhost:8080/health
HTTP/1.1 200 OK
Content-Type: application/json
Content-Length: 16

{"status": "ok"}
```

## QEMU configuration matrix (7.2.22)

Each case booted `build/kernel.bin` with `-serial file:... -display none -no-reboot -m 128M` and an e1000 NIC, with 6s timeout:

| QEMU command options | Boot milestone reached | e1000 driver |
|---|---|---|
| `qemu-system-i386 -accel tcg` | Yes | Initialized |
| `qemu-system-i386 -machine pc -cpu qemu32` | Yes | Initialized |
| `qemu-system-i386 -m 256M` | Yes | Initialized |
| `qemu-system-x86_64 -machine pc` | Yes | Initialized |
| `qemu-system-x86_64 -cpu pentium3` | Yes | Initialized |
| `-device e1000,netdev=net0` | Yes | Initialized |
| `-device e1000-82540em,netdev=net0` | Yes | Initialized |
| `-device e1000-82544gc,netdev=net0` | Yes | Not found (no networking) |
| `-device e1000-82545em,netdev=net0` | Yes | Not found (no networking) |

The last two rows are a driver limitation, not a boot failure: `src/network/e1000.h` matches only PCI vendor `0x8086` device `0x100E`, so the kernel prints `e1000_init: e1000 device not found` and `KERNEL: Network initialization failed; continuing without networking`, then reaches `KERNEL: Entering network loop`.

## Not verified

- VirtualBox, VMware and Hyper-V boots (no hypervisor binaries on this host).
- Real x86 hardware / USB boot (no physical machine available).
- KVM hardware acceleration (no `/dev/kvm`).
- QEMU versions other than 5.2.0 and 7.2.22.
