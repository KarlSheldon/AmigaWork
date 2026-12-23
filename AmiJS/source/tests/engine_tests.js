/* AmiJS engine regression tests; run with AmiJS.soft.exe or AmiJS.fpu.exe. */
function assert(condition, message) {
    if (!condition) throw new Error(message || "assertion failed");
}
function near(actual, expected, epsilon, message) {
    assert(Math.abs(actual - expected) <= epsilon,
           (message || "not near") + ": " + actual + " vs " + expected);
}

assert(2 + 3 * 4 === 14, "integer arithmetic");
near(7 / 2, 3.5, 0, "non-integral division");
near(Math.sqrt(2), 1.4142135623730951, 1e-12, "hardware/software square root");
near(Math.sin(Math.PI / 2), 1, 1e-12, "sine");
near(Math.pow(2, 10), 1024, 0, "power");

assert("Ami" + "JS" === "AmiJS", "string concatenation");
assert("abcdef".slice(1, 4) === "bcd", "string slice");
assert("a,b,c".split(",").join("-") === "a-b-c", "split and join");

var array = [1, 2, 3];
array.push(4);
assert(array.length === 4 && array[3] === 4, "array operations");
assert(array.map(function (x) { return x * x; }).join(",") === "1,4,9,16", "array map");

var object = { name: "Amiga", cpus: [68040, 68060] };
assert(object.name === "Amiga" && object.cpus[1] === 68060, "object properties");
assert(JSON.parse(JSON.stringify(object)).cpus[0] === 68040, "JSON round trip");

function outer(x) {
    return function (y) { return x + y; };
}
assert(outer(40)(2) === 42, "closure");

var caught = false;
try {
    throw new Error("expected");
} catch (error) {
    caught = error.message === "expected";
}
assert(caught, "exception handling");
assert(/^Ami(JS|Telnet)$/.test("AmiJS"), "regular expression match");
assert("68060".replace(/(\d+)/, "CPU $1") === "CPU 68060", "regular expression replace");

print("AMIGAS_ENGINE_TESTS_PASSED");
