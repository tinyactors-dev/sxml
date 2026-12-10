"""End-to-end CLI tests for `sxml compile` and `.sxmlc` execution."""
from pathlib import Path
import subprocess
import sys
import tempfile

CLI = Path(sys.argv[1]).resolve()


def run_cli(*args, expected_exit=0, stdin_bytes=None):
    result = subprocess.run(
        [str(CLI), *map(str, args)],
        input=stdin_bytes,
        capture_output=True,
    )
    if result.returncode != expected_exit:
        raise AssertionError(
            f"command {result.args!r} exited {result.returncode}, expected {expected_exit}\n"
            f"stdout={result.stdout!r}\nstderr={result.stderr!r}"
        )
    return result


def main():
    with tempfile.TemporaryDirectory() as raw_directory:
        workspace = Path(raw_directory)

        orders_xml = workspace / "orders.xml"
        orders_xml.write_text(
            "<orders>"
            "<order id='ord-1' status='paid'><line price='12.50' qty='2'/></order>"
            "<order id='ord-2' status='pending'><line price='40.00' qty='1'/></order>"
            "<order id='ord-3' status='paid'><line price='5.00' qty='3'/></order>"
            "</orders>",
            encoding="utf-8",
        )

        # 1. XPath compile (--language + --expression + --param) -> sxml xpath --compiled
        xpath_expr = (
            "sum(/orders/order[@status = $wanted]/line ! "
            "(xs:decimal(@price) * xs:integer(@qty)))"
        )
        xpath_bin = workspace / "revenue.sxmlc"
        run_cli(
            "compile",
            "--language=xpath",
            "--param=wanted=paid",
            f"--expression={xpath_expr}",
            f"--output={xpath_bin}",
        )
        assert xpath_bin.read_bytes().startswith(b"SXMLC\x00")
        direct_xpath = run_cli(
            "xpath",
            f"--context-item={orders_xml}",
            "--param=wanted=paid",
            xpath_expr,
        )
        compiled_xpath = run_cli(
            "xpath",
            "--compiled",
            f"--context-item={orders_xml}",
            "--param=wanted=paid",
            xpath_bin,
        )
        assert direct_xpath.stdout == compiled_xpath.stdout == b"40\n", (
            direct_xpath.stdout,
            compiled_xpath.stdout,
        )

        # 2. XQuery compile (extension inferred) -> sxml xquery auto-detects .sxmlc
        query_file = workspace / "summary.xq"
        query_file.write_text(
            "declare namespace output = 'http://www.w3.org/2010/xslt-xquery-serialization';\n"
            "declare option output:method 'xml';\n"
            "declare option output:omit-xml-declaration 'yes';\n"
            "declare variable $tier external;\n"
            "<report tier='{$tier}'>{\n"
            "  for $o in /orders/order[@status = 'paid'] order by $o/@id return\n"
            "    <paid id='{$o/@id}'/>\n"
            "}</report>\n",
            encoding="utf-8",
        )
        xquery_bin = workspace / "summary.sxmlc"
        run_cli("compile", f"--output={xquery_bin}", query_file)
        assert xquery_bin.read_bytes().startswith(b"SXMLC\x00")
        direct_xquery = run_cli(
            "xquery",
            f"--context-item={orders_xml}",
            "--param=tier=enterprise",
            query_file,
        )
        compiled_xquery = run_cli(
            "xquery",
            f"--context-item={orders_xml}",
            "--param=tier=enterprise",
            xquery_bin,
        )
        assert direct_xquery.stdout == compiled_xquery.stdout
        assert (
            compiled_xquery.stdout
            == b'<report tier="enterprise"><paid id="ord-1"/><paid id="ord-3"/></report>\n'
        )

        # 3. XSLT compile (extension inferred, static param) -> sxml transform auto-detects .sxmlc
        stylesheet_file = workspace / "invoice.xsl"
        stylesheet_file.write_text(
            "<xsl:stylesheet version='4.0' xmlns:xsl='http://www.w3.org/1999/XSL/Transform'>\n"
            "  <xsl:output method='xml' omit-xml-declaration='yes'/>\n"
            "  <xsl:param name='currency' static='yes' select=\"'USD'\"/>\n"
            "  <xsl:template match='orders'>\n"
            "    <ledger currency='{$currency}'><xsl:apply-templates select='order[@status=\"paid\"]'/></ledger>\n"
            "  </xsl:template>\n"
            "  <xsl:template match='order'>\n"
            "    <entry id='{@id}'/>\n"
            "  </xsl:template>\n"
            "</xsl:stylesheet>\n",
            encoding="utf-8",
        )
        xslt_bin = workspace / "invoice.sxmlc"
        run_cli("compile", "--param=currency=EUR", f"--output={xslt_bin}", stylesheet_file)
        assert xslt_bin.read_bytes().startswith(b"SXMLC\x00")
        direct_xslt = run_cli(
            "transform", "--param=currency=EUR", stylesheet_file, orders_xml
        )
        compiled_xslt = run_cli("transform", xslt_bin, orders_xml)
        assert direct_xslt.stdout == compiled_xslt.stdout
        assert (
            compiled_xslt.stdout
            == b'<ledger currency="EUR"><entry id="ord-1"/><entry id="ord-3"/></ledger>\n'
        )

        # 4. C source byte-array output (--format=c --symbol=...)
        c_out = run_cli(
            "compile",
            "--format=c",
            "--symbol=invoice_program",
            "--param=currency=EUR",
            stylesheet_file,
        )
        c_text = c_out.stdout.decode("utf-8")
        assert "static const uint8_t invoice_program[] = {" in c_text
        assert "static const size_t invoice_program_byte_count = " in c_text

        # 5. Error paths: wrong language, corrupt image, missing --language, bad --symbol
        run_cli("xpath", "--compiled", xquery_bin, expected_exit=1)
        run_cli("xquery", xslt_bin, expected_exit=1)
        run_cli("transform", xquery_bin, orders_xml, expected_exit=1)

        truncated = workspace / "truncated.sxmlc"
        truncated.write_bytes(xquery_bin.read_bytes()[:20])
        run_cli("xquery", truncated, expected_exit=1)

        run_cli("compile", "--expression=1 + 2", expected_exit=2)
        run_cli(
            "compile",
            "--format=c",
            "--symbol=123bad",
            "--language=xpath",
            "--expression=1 + 2",
            expected_exit=2,
        )


if __name__ == "__main__":
    main()
