#!/usr/bin/env python3
"""End-to-end CLI round-trip test for `sxml bundle`, `sxml bundle inspect`, and `sxml run`."""

import json
import pathlib
import subprocess
import sys
import tarfile
import tempfile


def run(cmd: list[str], *, check: bool = True) -> subprocess.CompletedProcess[str]:
    result = subprocess.run(cmd, capture_output=True, text=True)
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

        bundle_tgz = root / "orders.tar.gz"
        run([
            sxml, "bundle",
            "--name=orders",
            "--base-uri=sxml-bundle://orders/",
            "--entrypoint=main.xq",
            "--exi",
            "--gzip",
            f"--entry=main.xq={root / 'main.xq'}",
            f"--entry=format.xsl={root / 'format.xsl'}",
            f"--entry=validate.sch={root / 'validate.sch'}",
            f"--entry=data/order.xml={order_path}",
            f"--entry=data/rates.json={root / 'rates.json'}",
            "--output", str(bundle_tgz),
        ])

        # Verify standard Python tarfile (POSIX ustar + gzip) reads it and manifest is first!
        with tarfile.open(bundle_tgz, mode="r:gz") as archive:
            names = archive.getnames()
            assert names[0] == "sxml-bundle.xml", f"expected manifest first, got {names}"
            assert len(names) == 6, f"expected 6 entries, got {names}"

        # Inspect in text, json, and xml formats.
        text_inspect = run([sxml, "bundle", "inspect", str(bundle_tgz)]).stdout
        assert "bundle: orders (tar.gz)" in text_inspect
        assert "sxml-bundle://orders/main.xq" in text_inspect

        json_inspect = json.loads(
            run([sxml, "bundle", "inspect", str(bundle_tgz), "--format=json"]).stdout
        )
        assert json_inspect["name"] == "orders"
        assert json_inspect["compressed"] is True
        assert json_inspect["entrypointLanguage"] == "xquery"
        assert len(json_inspect["entries"]) == 5

        xml_inspect = run([sxml, "bundle", "inspect", str(bundle_tgz), "--format=xml"]).stdout
        assert 'xmlns="urn:sxml:bundle:1"' in xml_inspect

        # Execute entrypoint via `sxml run`!
        run_out = run([sxml, "run", "--method=text", str(bundle_tgz)]).stdout.strip()
        assert run_out == "ORDER#7:75|TAX=0.21", f"unexpected run output: {run_out!r}"

        # Execute Schematron entry against external input XML via `sxml run --entry=...`!
        svrl_out = run([
            sxml, "run",
            "--entry=sxml-bundle://orders/validate.sch",
            str(bundle_tgz),
            str(order_path),
        ]).stdout
        assert "schematron-output" in svrl_out

        # Emit C byte array with `--format=c`.
        c_out = run([
            sxml, "bundle",
            "--name=orders",
            "--format=c",
            "--symbol=orders_bundle",
            f"--entry=data/rates.json={root / 'rates.json'}",
        ]).stdout
        assert "static const uint8_t orders_bundle[" in c_out

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
