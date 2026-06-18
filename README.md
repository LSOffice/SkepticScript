# Extension

uncertainty-based esolang where values are not always fully
deterministic

Booleans can be true, false, or unknown. Integers have an epsilon range,
so an integer value can behave as n +/- e, where larger integer values have a
larger possible uncertainty range

The language also has space locality: values are expected to stay the same
inside a local execution block, but there is still a 1-in-100 chance that a
value changes unexpectedly even inside that block

Top-level functions can be declared with `do { ... } as name(param)` and
called with `name(arg)`

Integer helper calls `lower_b(count)` and `upper_b(count)` print the current
possible epsilon range for an integer variable
