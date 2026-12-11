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
    cmd: list[str],
    *,
    check: bool = True,
    env: dict[str, str] | None = None,
    cwd: pathlib.Path | None = None,
) -> subprocess.CompletedProcess[str]:
    result = subprocess.run(cmd, capture_output=True, text=True, env=env, cwd=cwd)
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
            "let $doc := fn:doc('fast://orders/data/order.xml')\n"
            "let $fmt := fn:transform(map {\n"
            "  'stylesheet-location': 'fast://orders/format.xsl',\n"
            "  'source-node': $doc\n"
            "})?output\n"
            "let $rates := fn:json-doc('fast://orders/data/rates.json')\n"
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
            "--base-uri=fast://orders/",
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
            assert names[0] == "fast.xml", f"expected manifest first, got {names}"
            assert len(names) == 6, f"expected 6 entries, got {names}"

        # Inspect in text, json, and xml formats.
        text_inspect = run([sxml, "bundle", "inspect", str(bundle_fast)]).stdout
        assert "bundle: orders (compressed)" in text_inspect
        assert "fast://orders/main.xq" in text_inspect

        json_inspect = json.loads(
            run([sxml, "bundle", "inspect", str(bundle_fast), "--format=json"]).stdout
        )
        assert json_inspect["name"] == "orders"
        assert json_inspect["compressed"] is True
        assert json_inspect["entrypointLanguage"] == "xquery"
        assert len(json_inspect["entries"]) == 5

        xml_inspect = run([sxml, "bundle", "inspect", str(bundle_fast), "--format=xml"]).stdout
        assert 'xmlns="urn:sxml:fast:1"' in xml_inspect

        # Execute entrypoint via `sxml run`!
        run_out = run([sxml, "run", "--method=text", str(bundle_fast)]).stdout.strip()
        assert run_out == "ORDER#7:75|TAX=0.21", f"unexpected run output: {run_out!r}"

        # Execute Schematron entry against external input XML via `sxml run --entry=...`!
        svrl_out = run([
            sxml, "run",
            "--entry=fast://orders/validate.sch",
            str(bundle_fast),
            str(order_path),
        ]).stdout
        assert "schematron-output" in svrl_out

        # Uncompressed `.fast` bundle (for zero-copy mmap / embedded use).
        bundle_raw = root / "orders-raw.fast"
        run([
            sxml, "bundle",
            "--name=orders",
            "--base-uri=fast://orders/",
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
            "--base-uri=fast://orders/",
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
            "--base-uri=fast://orders/",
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
            "--base-uri=fast://orders/",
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
                "--base-uri=fast://orders/",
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
                "--base-uri=fast://orders/",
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

        # ------------------------------------------------------------------
        # Convention-over-configuration: single file, directory, and fast.xml
        # ------------------------------------------------------------------
        conv_dir = root / "conventions"
        conv_dir.mkdir()

        # 1. Single lone XQuery file: `sxml bundle calc.xq` -> `./calc.fast`
        calc_xq = conv_dir / "calc.xq"
        calc_xq.write_text(
            "declare variable $x external := 6;\n"
            "declare variable $y external := 7;\n"
            "xs:integer($x) * xs:integer($y)\n",
            encoding="utf-8",
        )
        run([sxml, "bundle", str(calc_xq)], cwd=conv_dir)
        calc_fast = conv_dir / "calc.fast"
        assert calc_fast.is_file(), "expected default output calc.fast"
        calc_out = run([sxml, "run", str(calc_fast), "--param", "x=8", "--param", "y=9"]).stdout.strip()
        assert calc_out == "72", f"unexpected single-file calc output: {calc_out!r}"

        # Rebuilding without --force refuses to clobber calc.fast; with --executable --force succeeds!
        clobber = run([sxml, "bundle", str(calc_xq)], cwd=conv_dir, check=False)
        assert clobber.returncode != 0, "expected refusal without --force"
        run([sxml, "bundle", str(calc_xq), "--executable", "--force"], cwd=conv_dir)
        assert (calc_fast.stat().st_mode & 0o111) != 0
        direct_calc = run([str(calc_fast), "--param", "x=3", "--param", "y=14"], env=shebang_env).stdout.strip()
        assert direct_calc == "42", f"unexpected direct single-file exec output: {direct_calc!r}"

        # 2. Directory without manifest, lone runnable .xq + data/ + dotfile skipped
        solo_dir = conv_dir / "solo_app"
        (solo_dir / "data").mkdir(parents=True)
        (solo_dir / ".hidden").write_text("ignore me", encoding="utf-8")
        (solo_dir / "data" / "info.json").write_text('{"greeting":"hello"}', encoding="utf-8")
        (solo_dir / "report.xq").write_text(
            "fn:json-doc('fast://solo_app/data/info.json')?greeting || '!'\n",
            encoding="utf-8",
        )
        run([sxml, "bundle", str(solo_dir)], cwd=conv_dir)
        solo_fast = conv_dir / "solo_app.fast"
        assert solo_fast.is_file(), "expected solo_app.fast"
        solo_info = json.loads(
            run([sxml, "bundle", "inspect", str(solo_fast), "--format=json"]).stdout
        )
        assert solo_info["name"] == "solo_app"
        assert solo_info["entrypointUri"] == "fast://solo_app/report.xq"
        assert all(".hidden" not in e["uri"] for e in solo_info["entries"])
        solo_out = run([sxml, "run", "--method=text", str(solo_fast)]).stdout.strip()
        assert solo_out == "hello!", f"unexpected solo_app output: {solo_out!r}"

        # 3. Directory without manifest, main.xq + helper format.xsl + data/order.xml
        shop_dir = conv_dir / "shop"
        (shop_dir / "data").mkdir(parents=True)
        (shop_dir / "main.xq").write_text(
            "let $doc := fn:doc('fast://shop/data/order.xml')\n"
            "return string(fn:transform(map {\n"
            "  'stylesheet-location': 'fast://shop/format.xsl',\n"
            "  'source-node': $doc\n"
            "})?output)\n",
            encoding="utf-8",
        )
        (shop_dir / "format.xsl").write_text((root / "format.xsl").read_text(encoding="utf-8"), encoding="utf-8")
        (shop_dir / "data" / "order.xml").write_text(order_path.read_text(encoding="utf-8"), encoding="utf-8")
        run([sxml, "bundle", str(shop_dir)], cwd=conv_dir)
        shop_fast = conv_dir / "shop.fast"
        assert shop_fast.is_file(), "expected shop.fast"
        shop_out = run([sxml, "run", "--method=text", str(shop_fast)]).stdout.strip()
        assert shop_out == "ORDER#7:75", f"unexpected shop output: {shop_out!r}"

        if sdk_dir.is_dir():
            # Running in parent of shop/ gives a clear error when ./shop is a directory.
            dir_clash = run([sxml, "bundle", str(shop_dir), "--format=exe"], cwd=conv_dir, check=False)
            assert dir_clash.returncode != 0
            assert "is a directory" in dir_clash.stderr
            # Running from an output subdir writes ./shop with no -o flag!
            out_dir = conv_dir / "dist"
            out_dir.mkdir()
            run([sxml, "bundle", str(shop_dir), "--format=exe"], cwd=out_dir)
            shop_exe = out_dir / "shop"
            assert shop_exe.is_file(), "expected default exe dist/shop"
            shop_exe_out = run([str(shop_exe), "--method=text"]).stdout.strip()
            assert shop_exe_out == "ORDER#7:75", f"unexpected shop exe output: {shop_exe_out!r}"

        # 4. Ambiguous directory (two .xq files, no main.*, no fast.xml) -> usage error
        ambig_dir = conv_dir / "ambig"
        ambig_dir.mkdir()
        (ambig_dir / "a.xq").write_text("1", encoding="utf-8")
        (ambig_dir / "b.xq").write_text("2", encoding="utf-8")
        ambig_res = run([sxml, "bundle", str(ambig_dir)], cwd=conv_dir, check=False)
        assert ambig_res.returncode == 2, f"expected usage error (2), got {ambig_res.returncode}"
        assert "fast.xml" in ambig_res.stderr or "--entrypoint" in ambig_res.stderr

        # 5. Directory with fast.xml manifest (invoked by directory OR directly by fast.xml)
        manifest_dir = conv_dir / "manifested"
        (manifest_dir / "src").mkdir(parents=True)
        (manifest_dir / "src" / "entry.xq").write_text(
            "string(fn:doc('fast://custom/order.xml')/order/@id)\n", encoding="utf-8"
        )
        (manifest_dir / "src" / "order.xml").write_text("<order id='99'/>", encoding="utf-8")
        (manifest_dir / "fast.xml").write_text(
            '<bundle xmlns="urn:sxml:fast:1" version="1" name="custom" base-uri="fast://custom/" exi="true">\n'
            '  <entrypoint uri="entry.xq" language="xquery"/>\n'
            '  <entries>\n'
            '    <entry source="src/entry.xq" uri="entry.xq"/>\n'
            '    <entry source="src/order.xml" uri="order.xml"/>\n'
            '  </entries>\n'
            '</bundle>\n',
            encoding="utf-8",
        )
        run([sxml, "bundle", str(manifest_dir)], cwd=conv_dir)
        custom_fast = conv_dir / "custom.fast"
        assert custom_fast.is_file(), "expected custom.fast from manifest name"
        custom_info = json.loads(
            run([sxml, "bundle", "inspect", str(custom_fast), "--format=json"]).stdout
        )
        assert custom_info["name"] == "custom"
        assert custom_info["entrypointUri"] == "fast://custom/entry.xq"
        order_entry = next(e for e in custom_info["entries"] if e["uri"].endswith("order.xml"))
        assert order_entry["encoding"] == "exi", f"expected EXI from fast.xml, got {order_entry}"
        custom_out = run([sxml, "run", "--method=text", str(custom_fast)]).stdout.strip()
        assert custom_out == "99", f"unexpected manifest output: {custom_out!r}"

        # Also invoke directly on fast.xml path!
        manifest_out_fast = conv_dir / "direct-manifest.fast"
        run([sxml, "bundle", str(manifest_dir / "fast.xml"), "-o", str(manifest_out_fast)])
        direct_manifest_out = run([sxml, "run", "--method=text", str(manifest_out_fast)]).stdout.strip()
        assert direct_manifest_out == "99"

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
