"""Exercise the packaged example through its normal CLI entry points."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import time

if sys.platform != "win32":
    import resource

CLI = Path(sys.argv[1]).resolve()
PROJECTION_BUILDER = Path(sys.argv[2]).resolve()
PROJECTION_QUERY = Path(sys.argv[3]).resolve()
TESTS = Path(__file__).resolve().parent
SAMPLE = TESTS.parents[1] / "examples" / "indexed-pages"
WRAPPER = [sys.executable, str(SAMPLE / "indexed-pages.py"), "--sxml", str(CLI)]


def run(command, *args, succeeds=True):
    result = subprocess.run([*command, *map(str, args)], capture_output=True, text=True)
    if (result.returncode == 0) != succeeds:
        raise AssertionError((result.args, result.returncode, result.stdout, result.stderr))
    return result.stdout.strip()


def query(store, *args):
    return json.loads(run(WRAPPER, "query", store, *args, "--metrics"))


def current(store):
    return (store / "CURRENT").read_text().strip()


def interrupt_build(directory, store, generation):
    source = directory / "interrupt.xml"
    run([str(CLI)], "transform", "--param=count=10000", f"--output={source}",
        TESTS / "input/xslt/indexed-pages-many.xsl")
    command = [*WRAPPER, "build", str(source), str(store), "--key", "sku", "--page-size", "1"]
    with subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True) as child:
        deadline = time.monotonic() + 20
        while child.poll() is None and not list(store.glob(".build-*/pages/.page-*.tmp")):
            if time.monotonic() >= deadline:
                child.kill()
                raise AssertionError("Builder did not stage a result page")
            time.sleep(0.01)
        if child.poll() is not None:
            raise AssertionError(("Build ended before interruption", child.communicate()))
        child.terminate()
        child.communicate(timeout=10)
        assert child.returncode == 130
    assert current(store) == generation and not list(store.glob(".build-*"))


def main(directory):
    if sys.platform != "win32":
        _, hard = resource.getrlimit(resource.RLIMIT_NOFILE)
        soft = 64 if hard == resource.RLIM_INFINITY else min(64, hard)
        resource.setrlimit(resource.RLIMIT_NOFILE, (soft, hard))

    osm = SAMPLE / "osm.xml"
    store = directory / "osm"
    run(WRAPPER, "build", osm, store, "--profile", "osm", "--page-size", 3)
    xml = current(store)
    hit = query(store, "lookup", "--id", 102)
    assert hit["pages"] == ["page-0.xml"] and "Example" in hit["answer"]
    assert query(store, "lookup", "--id", -3)["pages"] == []
    answer = query(store, "join")
    assert answer["pages"] == ["page-0.xml"]
    assert answer["answer"] == "ways=1\ndistinct-refs=3\nresolved=2\nlatitude-total=99.5\nlongitude-total=13.2"

    run(WRAPPER, "build", osm, store, "--codec", "exi", "--profile", "osm", "--page-size", 3)
    exi = current(store)
    assert exi != xml
    assert query(store, "lookup", "--id", 102)["answer"] == hit["answer"]
    assert query(store, "join")["answer"] == answer["answer"]
    assert query(store, "lookup", "--id", 102, "--generation", xml) == hit

    # A source that fails after a page was written must not replace CURRENT.
    broken = TESTS / "input/xslt/indexed-pages-invalid.xml"
    run(WRAPPER, "build", broken, store, "--page-size", 1, succeeds=False)
    assert current(store) == exi and not list(store.glob(".build-*"))
    assert query(store, "lookup", "--id", 102)["answer"] == hit["answer"]

    page = store / exi / "page-0.exi"
    page.rename(page.with_suffix(".missing"))
    run(WRAPPER, "query", store, "lookup", "--id", 102, succeeds=False)
    page.write_bytes(b"\x00")
    run(WRAPPER, "query", store, "lookup", "--id", 102, succeeds=False)
    assert query(store, "lookup", "--id", 102, "--generation", xml) == hit

    inventory = directory / "inventory"
    run(WRAPPER, "build", SAMPLE / "inventory.xml", inventory, "--key", "sku", "--page-size", 1)
    result = query(inventory, "lookup", "--name", "part", "--id", 700)
    assert result["pages"] == ["page-0.xml", "page-2.xml"] and result["answer"].count('sku="700"') == 2

    many = directory / "many.xml"
    run([str(CLI)], "transform", f"--output={many}", TESTS / "input/xslt/indexed-pages-many.xsl")
    many_store = directory / "many"
    run(WRAPPER, "build", many, many_store, "--key", "sku", "--page-size", 1)
    assert len(list((many_store / current(many_store)).glob("page-*.xml"))) == 140
    last = query(many_store, "lookup", "--name", "part", "--id", 140)
    assert last["directories"] == ["directory-2.xml"] and last["pages"] == ["page-139.xml"]
    if sys.platform != "win32":
        interrupt_build(directory, many_store, current(many_store))

    projected = directory / "projection"
    run(WRAPPER, "build-projection", osm, projected, "--builder", PROJECTION_BUILDER)
    for mode in ([], ["--runner", PROJECTION_QUERY]):
        assert run(WRAPPER, "query-projection", projected, "join", *mode) == answer["answer"]
        assert run(WRAPPER, "query-projection", projected, "lookup", "--id", 102, *mode) == "102|495000000|62000000"
        assert run(WRAPPER, "query-projection", projected, "lookup", "--id", 999, *mode) == ""
    generation = current(projected)
    run(WRAPPER, "build-projection", broken, projected, "--builder", PROJECTION_BUILDER, succeeds=False)
    assert current(projected) == generation and not list(projected.glob(".build-*"))
    (projected / generation / "node-pages.bin").write_bytes(b"\x00")
    for mode in ([], ["--runner", PROJECTION_QUERY]):
        run(WRAPPER, "query-projection", projected, "lookup", "--id", 102, *mode, succeeds=False)


with tempfile.TemporaryDirectory() as work:
    main(Path(work))
