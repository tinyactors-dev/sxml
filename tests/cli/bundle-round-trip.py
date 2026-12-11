#!/usr/bin/env python3
"""End-to-end CLI round-trip test for `sxml bundle`, `sxml bundle inspect`, and `sxml run`."""

import json
import os
import pathlib
import stat
import subprocess
import sys
import tarfile
import tempfile


def run(
    cmd: list[str], *, check: bool = True, env: dict[str, str] | None = None
) -> subprocess.CompletedProcess[str]:
    result = subprocess.run(cmd, capture_output=True, text=True, env=env)
    if check and result.returncode != 0:
        raise AssertionError(
            f"command failed ({result.returncode}): {cmd}\nstdout:\n{result.stdout}\nstderr:\n{result.stderr}"
        )
    return result


def main() -> int:
    sxml = sys.argv[1]
    with tempfile.TemporaryDirectory(prefix="sxml-bundle-cli-") as tmp:
        root = pathlib.Path(tmp)
        (root / "main.xq").write_text(
            "let $doc := fn:doc('sxml-bundle://orders/data/order.xml')\n"
            "let $fmt := fn:transform(map {\n"
            "  'stylesheet-location': 'sxml-bundle://orders/format.xsl',\n"
            "  'source-node': $doc\n"
            "})?output\n"
            "let $rates := fn:json-doc('sxml-bundle://orders/data/rates.json')\n"
            "return string($fmt) || '|TAX=' || $rates?tax",
            encoding="utf-8",
        )
        (root / "format.xsl").write_text(
            "<xsl:stylesheet version='3.0' xmlns:xsl='http://www.w3.org/1999/XSL/Transform'>"
            "  <xsl:template match='/order'>"
            "    <out>ORDER#<xsl:value-of select='@id'/>:<xsl:value-of select='sum(item/@price)'/></out>"
            "  </xsl:template>"
            "</xsl:stylesheet>",
            encoding="utf-8",
        )
        (root / "validate.sch").write_text(
            "<schema xmlns='http://purl.oclc.org/dsdl/schematron' queryBinding='xpath31'>"
            "  <pattern><rule context='order'>"
            "    <assert test='@id and count(item) &gt; 0'>order must have id and items</assert>"
            "  </rule></pattern>"
            "</schema>",
            encoding="utf-8",
        )
        order_path = root / "order.xml"
        order_path.write_text(
            "<order id='7'><item price='30'/><item price='45'/></order>",
            encoding="utf-8",
        )
        (root / "rates.json").write_text('{"tax":0.21}', encoding="utf-8")

        bundle_fast = root / "orders.fast"
        run([
            sxml, "bundle",
            "--name=orders",
            "--base-uri=sxml-bundle://orders/",
            "--entrypoint=main.xq",
            "--exi",
            f"--entry=main.xq={root / 'main.xq'}",
            f"--entry=format.xsl={root / 'format.xsl'}",
            f"--entry=validate.sch={root / 'validate.sch'}",
            f"--entry=data/order.xml={order_path}",
            f"--entry=data/rates.json={root / 'rates.json'}",
            "--output", str(bundle_fast),
        ])

        # Verify compressed default is a valid POSIX ustar+gzip container under the hood with manifest first!
        with tarfile.open(bundle_fast, mode="r:gz") as archive:
            names = archive.getnames()
            assert names[0] == "sxml-bundle.xml", f"expected manifest first, got {names}"
            assert len(names) == 6, f"expected 6 entries, got {names}"

        # Inspect in text, json, and xml formats.
        text_inspect = run([sxml, "bundle", "inspect", str(bundle_fast)]).stdout
        assert "bundle: orders (compressed)" in text_inspect
        assert "sxml-bundle://orders/main.xq" in text_inspect

        json_inspect = json.loads(
            run([sxml, "bundle", "inspect", str(bundle_fast), "--format=json"]).stdout
        )
        assert json_inspect["name"] == "orders"
        assert json_inspect["compressed"] is True
        assert json_inspect["entrypointLanguage"] == "xquery"
        assert len(json_inspect["entries"]) == 5

        xml_inspect = run([sxml, "bundle", "inspect", str(bundle_fast), "--format=xml"]).stdout
        assert 'xmlns="urn:sxml:bundle:1"' in xml_inspect

        # Execute entrypoint via `sxml run`!
        run_out = run([sxml, "run", "--method=text", str(bundle_fast)]).stdout.strip()
        assert run_out == "ORDER#7:75|TAX=0.21", f"unexpected run output: {run_out!r}"

        # Execute Schematron entry against external input XML via `sxml run --entry=...`!
        svrl_out = run([
            sxml, "run",
            "--entry=sxml-bundle://orders/validate.sch",
            str(bundle_fast),
            str(order_path),
        ]).stdout
        assert "schematron-output" in svrl_out

        # Uncompressed `.fast` bundle (for zero-copy mmap / embedded use).
        bundle_raw = root / "orders-raw.fast"
        run([
            sxml, "bundle",
            "--name=orders",
            "--base-uri=sxml-bundle://orders/",
            "--entrypoint=main.xq",
            "--uncompressed",
            f"--entry=main.xq={root / 'main.xq'}",
            f"--entry=format.xsl={root / 'format.xsl'}",
            f"--entry=data/order.xml={order_path}",
            f"--entry=data/rates.json={root / 'rates.json'}",
            "--output", str(bundle_raw),
        ])
        raw_inspect = run([sxml, "bundle", "inspect", str(bundle_raw)]).stdout
        assert "bundle: orders (uncompressed)" in raw_inspect
        raw_out = run([sxml, "run", "--method=text", str(bundle_raw)]).stdout.strip()
        assert raw_out == "ORDER#7:75|TAX=0.21", f"unexpected uncompressed run output: {raw_out!r}"

        # Emit C byte array with `--format=c`.
        c_out = run([
            sxml, "bundle",
            "--name=orders",
            "--uncompressed",
            "--format=c",
            "--symbol=orders_bundle",
            f"--entry=data/rates.json={root / 'rates.json'}",
        ]).stdout
        assert "static const uint8_t orders_bundle[" in c_out

        # Shebang executable `.fast` (`--executable`): direct OS execution + inspectable!
        exec_fast = root / "orders-exec.fast"
        run([
            sxml, "bundle",
            "--name=orders",
            "--base-uri=sxml-bundle://orders/",
            "--entrypoint=main.xq",
            "--exi",
            "--executable",
            f"--entry=main.xq={root / 'main.xq'}",
            f"--entry=format.xsl={root / 'format.xsl'}",
            f"--entry=data/order.xml={order_path}",
            f"--entry=data/rates.json={root / 'rates.json'}",
            "--output", str(exec_fast),
        ])
        assert exec_fast.read_bytes().startswith(b"#!/usr/bin/env sxml\n")
        assert bool(exec_fast.stat().st_mode & stat.S_IXUSR)
        # Inspect and `sxml run` still read shebang-prefixed `.fast` transparently.
        exec_inspect = run([sxml, "bundle", "inspect", str(exec_fast)]).stdout
        assert "bundle: orders (compressed)" in exec_inspect
        # Direct execution via kernel shebang (`#!/usr/bin/env sxml`).
        sxml_dir = str(pathlib.Path(sxml).resolve().parent)
        shebang_env = dict(os.environ)
        shebang_env["PATH"] = f"{sxml_dir}:{shebang_env.get('PATH', '')}"
        shebang_out = run([str(exec_fast), "--method=text"], env=shebang_env).stdout.strip()
        assert shebang_out == "ORDER#7:75|TAX=0.21", f"unexpected shebang output: {shebang_out!r}"

        # Standalone C app source (`--format=c-app`, both VM-only and --embed-sxml).
        c_app_vm = run([
            sxml, "bundle",
            "--name=orders",
            "--base-uri=sxml-bundle://orders/",
            "--entrypoint=main.xq",
            "--exi",
            "--format=c-app",
            f"--entry=main.xq={root / 'main.xq'}",
            f"--entry=format.xsl={root / 'format.xsl'}",
            f"--entry=data/order.xml={order_path}",
            f"--entry=data/rates.json={root / 'rates.json'}",
        ]).stdout
        assert "sxml_xquery_query_load(" in c_app_vm
        assert "sxml_xquery_query_create(" not in c_app_vm
        assert "sxml_exi_feature()" in c_app_vm
        assert "sxml_xslt_transform_feature()" in c_app_vm

        c_app_full = run([
            sxml, "bundle",
            "--name=orders",
            "--base-uri=sxml-bundle://orders/",
            "--entrypoint=main.xq",
            "--exi",
            "--format=c-app",
            "--embed-sxml",
            f"--entry=main.xq={root / 'main.xq'}",
            f"--entry=format.xsl={root / 'format.xsl'}",
            f"--entry=data/order.xml={order_path}",
            f"--entry=data/rates.json={root / 'rates.json'}",
        ]).stdout
        assert "sxml_embedded_bundle_main(" in c_app_full

        # If the build tree's SDK archive exists beside `sxml`, compile and execute
        # BOTH a VM-only native binary and a full `--embed-sxml` native binary!
        sdk_dir = pathlib.Path(sxml).resolve().parent.parent / "sdk"
        if (sdk_dir / "lib" / "libsxml_vm.a").is_file() and (sdk_dir / "lib" / "libsxml_full.a").is_file():
            vm_exe = root / "orders-vm"
            run([
                sxml, "bundle",
                "--name=orders",
                "--base-uri=sxml-bundle://orders/",
                "--entrypoint=main.xq",
                "--exi",
                "--uncompressed",
                "--format=exe",
                f"--entry=main.xq={root / 'main.xq'}",
                f"--entry=format.xsl={root / 'format.xsl'}",
                f"--entry=data/order.xml={order_path}",
                f"--entry=data/rates.json={root / 'rates.json'}",
                "--output", str(vm_exe),
            ])
            vm_out = run([str(vm_exe), "--method=text"]).stdout.strip()
            assert vm_out == "ORDER#7:75|TAX=0.21", f"unexpected vm exe output: {vm_out!r}"

            full_exe = root / "orders-full"
            run([
                sxml, "bundle",
                "--name=orders",
                "--base-uri=sxml-bundle://orders/",
                "--entrypoint=main.xq",
                "--exi",
                "--format=exe",
                "--embed-sxml",
                f"--entry=main.xq={root / 'main.xq'}",
                f"--entry=format.xsl={root / 'format.xsl'}",
                f"--entry=validate.sch={root / 'validate.sch'}",
                f"--entry=data/order.xml={order_path}",
                f"--entry=data/rates.json={root / 'rates.json'}",
                "--output", str(full_exe),
            ])
            full_out = run([str(full_exe), "--method=text"]).stdout.strip()
            assert full_out == "ORDER#7:75|TAX=0.21", f"unexpected full exe output: {full_out!r}"

            # Bun-style SXML_BE_SXML=1 escape hatch invokes the full embedded sxml CLI!
            be_sxml_env = dict(os.environ)
            be_sxml_env["SXML_BE_SXML"] = "1"
            cli_out = run([str(full_exe), "xpath", "20 + 22"], env=be_sxml_env).stdout.strip()
            assert cli_out == "42", f"unexpected SXML_BE_SXML output: {cli_out!r}"

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
