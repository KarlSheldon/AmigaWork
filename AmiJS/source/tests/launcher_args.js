function assert(condition, message) {
    if (!condition) throw new Error(message);
}
assert(scriptArgs.length === 2, "argument count");
assert(scriptArgs[0] === "hello world", "quoted argument forwarding");
assert(scriptArgs[1] === "42", "numeric argument forwarding");
print("AMIGAS_LAUNCHER_ARGUMENTS_PASSED");
quit(7);
