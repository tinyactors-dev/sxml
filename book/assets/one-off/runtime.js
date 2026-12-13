export function readInputs(fields, overrides) {
    if (overrides === undefined)
        overrides = {};
    if (typeof overrides !== 'object' || overrides === null || Array.isArray(overrides)) {
        throw new Error('A scenario must be an object');
    }
    const supplied = overrides;
    for (const key of Object.keys(supplied)) {
        if (!fields.some(field => field.key === key))
            throw new Error(`Unknown input ${key}`);
    }
    return Object.fromEntries(fields.map(field => {
        const value = Object.hasOwn(supplied, field.key) ? supplied[field.key] : field.defaultValue;
        if (typeof value !== 'number' || !Number.isFinite(value) ||
            value < field.minimum || value > field.maximum ||
            (field.step === 1 && !Number.isInteger(value))) {
            throw new Error(`${field.label} must be ${field.step === 1 ? 'an integer' : 'a number'} from ${field.minimum} to ${field.maximum}`);
        }
        return [field.key, value];
    }));
}
export function round(value, digits) {
    const scale = 10 ** digits;
    const magnitude = Math.abs(value) * scale;
    const midpoint = Math.floor(magnitude) + 0.5;
    // Repair binary representation error near a decimal tie.
    const adjusted = Math.abs(magnitude - midpoint) <= Number.EPSILON * magnitude ? midpoint : magnitude;
    return Math.sign(value) * Math.round(adjusted) / scale;
}
export function pmt(rate, periods, principal) {
    if (rate === 0)
        return -principal / periods;
    return principal * rate / Math.expm1(-periods * Math.log1p(rate));
}
export function sum(values) {
    return values.reduce((total, value) => total + value, 0);
}
export function countPositive(values) {
    return values.filter(value => value > 0).length;
}
