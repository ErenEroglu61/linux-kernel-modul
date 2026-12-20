import ctypes
import errno
import os
import subprocess
import sys
import tempfile
import time

MODULE_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "syscallmod")
MODULE_FILE = os.path.join(MODULE_DIR, "syscallmod.ko")
MODULE_NAME = "syscallmod"
NR_LOG, NR_FILEINFO, NR_MATH = 390, 391, 392
KERNEL_ADDR = ctypes.c_void_p(0xFFFFFFFF81000000)

libc = ctypes.CDLL(None, use_errno=True)
libc.syscall.restype = ctypes.c_long


class FileInfo(ctypes.Structure):
    _fields_ = [
        ("size", ctypes.c_uint64),
        ("mode", ctypes.c_uint32),
        ("uid", ctypes.c_uint32),
        ("gid", ctypes.c_uint32),
        ("nlink", ctypes.c_uint32),
    ]


class Math(ctypes.Structure):
    _fields_ = [
        ("a", ctypes.c_int64),
        ("b", ctypes.c_int64),
        ("result", ctypes.c_int64),
        ("op", ctypes.c_uint32),
        ("reserved", ctypes.c_uint32),
    ]


results = []


def check(name, ok, detail=""):
    results.append(bool(ok))
    tag = " OK " if ok else "HATA"
    suffix = f"  ({detail})" if detail and not ok else ""
    print(f"[{tag}] {name}{suffix}")


def syscall(nr, *args):
    ctypes.set_errno(0)
    ret = libc.syscall(ctypes.c_long(nr), *args)
    return ret, ctypes.get_errno()


def expect_err(name, ret, err, expected):
    check(name, ret == -1 and err == expected,
          f"ret={ret} errno={errno.errorcode.get(err, err)}")


def loaded():
    out = subprocess.run(["lsmod"], capture_output=True, text=True).stdout
    return any(line.split()[0] == MODULE_NAME
               for line in out.splitlines()[1:] if line.strip())


def sudo(*cmd):
    subprocess.run(["sudo", *cmd], check=True)


def kernel_log():
    return subprocess.run(["sudo", "dmesg"], capture_output=True, text=True).stdout


def do_math(a, op, b):
    m = Math(a, b, 0, ord(op), 0)
    ret, err = syscall(NR_MATH, ctypes.byref(m))
    return ret, err, m.result


def test_log():
    print("-- log")
    marker = f"syscallmod-test-{os.getpid()}-{time.time_ns()}"
    ret, err = syscall(NR_LOG, marker.encode())
    check("mesaj kabul edilir", ret == 0, f"ret={ret} errno={err}")
    time.sleep(0.5)
    check("mesaj kernel gunlugunde (dmesg)", marker in kernel_log())
    expect_err("NULL isaretci reddedilir", *syscall(NR_LOG, None), errno.EFAULT)
    expect_err("kernel adresi reddedilir", *syscall(NR_LOG, KERNEL_ADDR), errno.EFAULT)
    expect_err("256 bayttan uzun mesaj reddedilir",
               *syscall(NR_LOG, b"x" * 300), errno.EINVAL)


def test_fileinfo():
    print("-- fileinfo")
    info = FileInfo()
    ret, err = syscall(NR_FILEINFO, b"/etc/passwd", ctypes.byref(info))
    st = os.stat("/etc/passwd")
    check("/etc/passwd bilgisi stat ile ayni",
          ret == 0 and info.size == st.st_size and info.mode == st.st_mode
          and info.uid == st.st_uid and info.gid == st.st_gid,
          f"ret={ret} errno={err}")

    with tempfile.NamedTemporaryFile() as tmp:
        tmp.write(b"a" * 1234)
        tmp.flush()
        os.chmod(tmp.name, 0o640)

        info = FileInfo()
        ret, err = syscall(NR_FILEINFO, tmp.name.encode(), ctypes.byref(info))
        check("gecici dosyanin boyutu 1234 bayt",
              ret == 0 and info.size == 1234, f"ret={ret} size={info.size}")
        check("gecici dosyanin izinleri 0640",
              ret == 0 and (info.mode & 0o777) == 0o640,
              f"ret={ret} mode={oct(info.mode & 0o777)}")

    expect_err("olmayan dosya -> ENOENT",
               *syscall(NR_FILEINFO, b"/bu/yol/yok", ctypes.byref(FileInfo())),
               errno.ENOENT)
    expect_err("cikti kernel adresine -> EFAULT",
               *syscall(NR_FILEINFO, b"/etc/passwd", KERNEL_ADDR), errno.EFAULT)


def test_math():
    print("-- math")
    cases = [
        (12, "+", 30, 42),
        (12, "-", 30, -18),
        (12, "*", 30, 360),
        (-7, "/", 2, -3),
        (17, "%", 5, 2),
    ]
    for a, op, b, expected in cases:
        ret, err, result = do_math(a, op, b)
        check(f"{a} {op} {b} = {expected}",
              ret == 0 and result == expected, f"ret={ret} result={result}")

    errors = [
        ("sifira bolme -> EDOM", 1, "/", 0, errno.EDOM),
        ("toplama tasmasi -> EOVERFLOW", 2**63 - 1, "+", 1, errno.EOVERFLOW),
        ("carpma tasmasi -> EOVERFLOW", 2**62, "*", 4, errno.EOVERFLOW),
        ("LLONG_MIN / -1 -> EOVERFLOW", -2**63, "/", -1, errno.EOVERFLOW),
        ("gecersiz islem -> EINVAL", 1, "?", 1, errno.EINVAL),
    ]
    for name, a, op, b, code in errors:
        ret, err, _ = do_math(a, op, b)
        expect_err(name, ret, err, code)

    m = Math(1, 1, 0, ord("+"), 1)
    ret, err = syscall(NR_MATH, ctypes.byref(m))
    expect_err("reserved alan sifir degil -> EINVAL", ret, err, errno.EINVAL)
    expect_err("NULL isaretci -> EFAULT", *syscall(NR_MATH, None), errno.EFAULT)


def main():
    if not os.path.exists(MODULE_FILE):
        sys.exit(f"{MODULE_FILE} yok. Once syscallmod klasorunde 'make' calistirin.")
    if loaded():
        sys.exit("Modul zaten yuklu. Once: sudo rmmod syscallmod")

    print("-- yuklemeden once")
    expect_err("yuklu degilken cagri ENOSYS", *syscall(NR_LOG, b"test"), errno.ENOSYS)

    try:
        print("-- insmod")
        sudo("insmod", MODULE_FILE)
        check("insmod sonrasi modul yuklu", loaded())
        test_log()
        test_fileinfo()
        test_math()

        print("-- rmmod")
        sudo("rmmod", MODULE_NAME)
        check("rmmod sonrasi modul listede yok", not loaded())
        expect_err("kaldirildiktan sonra cagri ENOSYS",
                   *syscall(NR_LOG, b"test"), errno.ENOSYS)

        print("-- tekrar insmod")
        sudo("insmod", MODULE_FILE)
        ret, err, result = do_math(2, "*", 21)
        check("yeniden yuklenince calisir", ret == 0 and result == 42,
              f"ret={ret} result={result}")
    except Exception as e:
        check("beklenmeyen hata", False, repr(e))
        print(kernel_log()[-800:])
    finally:
        if loaded():
            subprocess.run(["sudo", "rmmod", MODULE_NAME])

    failed = results.count(False)
    if failed:
        print(f"\n{failed} test basarisiz (toplam {len(results)}).")
    else:
        print(f"\nTum testler basarili ({len(results)} kontrol).")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
