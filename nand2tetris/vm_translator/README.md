## VM Translator

- [x] stop using whitespace to separate token. `push constant 1//comment` should work. 
- [ ] more detailed error message + tests. display the location in the source of the error.
- [ ] display a snippet of the _ line and an arrow pointing to the location of the error.
- [ ] use utest instead of acutest (so we can make use of ubench)
- [ ] add benchmark using ubench.
- [ ] improved literal validation (integer maximum value, ...)
- [ ] add fuzz tests.

## Guidelines

1. Think about what the callee can do / supposed to do when the function returns error. Minimize what the callee needs to know about your fn.
2. Use `assert` on invalid / unreachable states.