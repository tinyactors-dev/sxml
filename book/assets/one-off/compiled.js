// Generated from the workbook.
import { readInputs, round, pmt, sum, countPositive } from './runtime.js';
export const inputs = [
    { "key": "principal", "label": "Principal ($)", "minimum": 1, "maximum": 1.0E7, "step": 0.01, "defaultValue": 240000 },
    { "key": "annualRate", "label": "Annual rate (0.05 = 5%)", "minimum": 0, "maximum": 0.3, "step": 0.0001, "defaultValue": 0.05 },
    { "key": "termMonths", "label": "Term (months)", "minimum": 1, "maximum": 360, "step": 1, "defaultValue": 360 },
    { "key": "monthlyExtra", "label": "Extra each month ($)", "minimum": 0, "maximum": 1.0E7, "step": 0.01, "defaultValue": 200 },
    { "key": "extraMonth", "label": "One-off payment month", "minimum": 1, "maximum": 360, "step": 1, "defaultValue": 12 },
    { "key": "extraAmount", "label": "One-off payment ($)", "minimum": 0, "maximum": 1.0E7, "step": 0.01, "defaultValue": 500 },
];
export const outputs = [
    { "key": "scheduledPayment", "label": "Scheduled payment" },
    { "key": "payoffMonth", "label": "Payoff month" },
    { "key": "totalInterest", "label": "Total interest" },
];
export const columns = [
    { "key": "month", "label": "Month" },
    { "key": "opening", "label": "Opening balance" },
    { "key": "payment", "label": "Payment" },
    { "key": "interest", "label": "Interest" },
    { "key": "closing", "label": "Closing balance" },
];
export function evaluateCells(values = {}) {
    const args = readInputs(inputs, values);
    const cells = {};
    const columnValues = (column, first, last) => Array.from({ length: last - first + 1 }, (_, i) => cells[column + (first + i)]);
    function formulaD2() {
        return ((cells["B3"] === 0)
            ? round((cells["B2"] / cells["B4"]), 2)
            : round((-pmt((cells["B3"] / 12), cells["B4"], cells["B2"])), 2));
    }
    function formulaB11() {
        return cells["B2"];
    }
    function formulaD11(row) {
        return round(((cells["B" + row] * cells["B3"]) / 12), 2);
    }
    function formulaC11(row) {
        return ((cells["B" + row] === 0)
            ? 0
            : ((cells["A" + row] >= cells["B4"])
                ? round((cells["B" + row] + cells["D" + row]), 2)
                : Math.min(round((cells["B" + row] + cells["D" + row]), 2), round(((cells["D2"] + cells["B5"]) + ((cells["A" + row] === cells["B6"])
                    ? cells["B7"]
                    : 0)), 2))));
    }
    function formulaE11(row) {
        return Math.max(0, round(((cells["B" + row] + cells["D" + row]) - cells["C" + row]), 2));
    }
    function formulaB12(row) {
        return cells["E" + (row - 1)];
    }
    function formulaD3() {
        return countPositive(columnValues("C", 11, 370));
    }
    function formulaD4() {
        return round(sum(columnValues("D", 11, 370)), 2);
    }
    cells["B2"] = args["principal"];
    cells["B3"] = args["annualRate"];
    cells["B4"] = args["termMonths"];
    cells["D2"] = formulaD2();
    cells["B11"] = formulaB11();
    cells["A11"] = 1;
    cells["D11"] = formulaD11(11);
    cells["B5"] = args["monthlyExtra"];
    cells["B6"] = args["extraMonth"];
    cells["B7"] = args["extraAmount"];
    cells["C11"] = formulaC11(11);
    cells["E11"] = formulaE11(11);
    for (let row = 12; row <= 369; row += 1) {
        cells["B" + row] = formulaB12(row);
        cells["A" + row] = row - 10;
        cells["D" + row] = formulaD11(row);
        cells["C" + row] = formulaC11(row);
        cells["E" + row] = formulaE11(row);
    }
    cells["B370"] = formulaB12(370);
    cells["A370"] = 360;
    cells["D370"] = formulaD11(370);
    cells["C370"] = formulaC11(370);
    cells["D3"] = formulaD3();
    cells["D4"] = formulaD4();
    cells["E370"] = formulaE11(370);
    return cells;
}
export function calculate(values = {}) {
    const cells = evaluateCells(values);
    const summary = {
        "scheduledPayment": cells["D2"],
        "payoffMonth": cells["D3"],
        "totalInterest": cells["D4"],
    };
    const schedule = [];
    for (let row = 11; row <= 370; row += 1) {
        if (schedule.length >= summary.payoffMonth)
            break;
        schedule.push({
            "month": cells["A" + row],
            "opening": cells["B" + row],
            "payment": cells["C" + row],
            "interest": cells["D" + row],
            "closing": cells["E" + row],
        });
    }
    return { summary, schedule };
}
