```

BenchmarkDotNet v0.15.2, Linux Ubuntu 26.04 LTS (Resolute Raccoon)
Intel Core Ultra 7 155H 4.80GHz, 1 CPU, 22 logical and 16 physical cores
.NET SDK 10.0.109
  [Host]     : .NET 10.0.9 (10.0.926.27113), X64 RyuJIT AVX2
  DefaultJob : .NET 10.0.9 (10.0.926.27113), X64 RyuJIT AVX2


```
| Method                        | Mean         | Error       | StdDev      |
|------------------------------ |-------------:|------------:|------------:|
| countGreaterThanInt           |     1.053 μs |   0.0052 μs |   0.0046 μs |
| enumerableCountGreaterThanInt | 7,003.632 μs | 139.7589 μs | 217.5878 μs |
