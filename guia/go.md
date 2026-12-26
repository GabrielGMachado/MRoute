## Go, C e C++

`extern fn receipt(total: money) -> string { errors: { PrinterOff: 503 } }` é uma função Go na pasta do módulo:
`func Receipt(c *rt.Ctx, total int64) (string, error)`, com `import "app/rt"`; para falhar, `rt.Fail("PrinterOff")`. Ela pode
rodar mais de uma vez e não usa o banco. `extern c fn validBarcode(code: string) -> bool` é uma função em `.c` ou `.cpp`
(em C++, dentro de `extern "C"`): `bool valid_barcode(const char *code, size_t code_len)`.
