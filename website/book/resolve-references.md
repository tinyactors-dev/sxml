<!-- Generated from docs/book/book.xml. -->

# Make every reference explicit

In `D11`, the interest formula reads `B11` and `$B$3`. When Excel fills the formula down one row, the first address becomes `B12`. The second stays at `B3`. The column and row dollar signs are independent.

## Resolve before you generate

OOXML can store a shared formula once and point neighboring cells back to it. The resolver computes the row and column offset from the original cell and applies it to the relative parts of each reference. Every read in the result names one concrete cell. A range becomes a sequence of reads in row order.

Next, visit each cell’s dependencies before adding the cell to the output order. The same walk detects an unknown cell or a cycle and can name the address that blocked compilation.

```sh
./compile.sh loan.xlsx interface-base.xml build
sxml xpath --context-item=build/program.xml --method=xml   '//cell[@id="D11"]'
```

The emitted tree reads `B11` and `B3`, then applies multiplication, division, and rounding. This is the version of the formula the emitter receives even if the workbook stores it as part of a shared group.

