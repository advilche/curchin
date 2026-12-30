# CUrchin compiler
CUrchin is a hand-written single pass, ahead of time compiler in C. It will soon make use of a recursive-descent parser. It has started with a very small C subset, currently in tokenizing phase. For example...

```c
return 21;
```

```bash
Type: keyword
Text: return
Length: 6

Type: constant
Text: 21
Length: 2

Type: special
Text: ;
Length: 1
```
## Usage

```bash
make
./parser --debug main.c  # print tokens, parse trace and AST
./parser main.c -o out   # also write out.s and out.o, and link out
./out; echo $?
```

Code generation targets ARM64. An exit status holds only the low 8 bits of the
return value.

## Quality

```bash
make test        # 103 tests
make benchmark   # phase timings and throughput
make memcheck    # sanitizers and leaks
make leakcheck   # every byte the compiler never frees
make coverage    # 82% line, 76% branch at the 3744dae baseline
```

Methods are in [docs/quality.md](docs/quality.md), measurements in
[docs/baseline.md](docs/baseline.md).

## Contributing

Pull requests are welcome. For major changes, please open an issue first
to discuss what you would like to change.

Please make sure to update tests as appropriate.

## License
[MIT](https://choosealicense.com/licenses/mit/)
