# Runtime գրադարանի սպեցիֆիկացիա

**Կարգավիճակ՝** ամբողջական
**Իրականացման կարգ՝** 08
**Սկզբնաղբյուր՝** `runtime/include/*.h`, `runtime/src/*.c`
**Թեստեր՝** `runtime/tests/abi_test.c`, `texts_test.c`, `arrays_test.c`,
`numbers_test.c`, `io_test.c`, `errors_test.c`
**Նորմատիվ հիմք՝** [`00-language.md`](00-language.md),
[`runtime/design.md`](../runtime/design.md)
**ABI հայտարարությունները՝** [`09-runtimeabi-spec.md`](09-runtimeabi-spec.md)

## 1. Նպատակը և սահմանը

`avium-runtime`-ը C17 static library է, որը տրամադրում է Կեռասի
ծրագրերի կատարման ժամանակ անհրաժեշտ այն գործողությունները, որոնք
նպատակահարմար չէ ամբողջությամբ արտածել գեներացված կոդում.

- դինամիկ տեքստերի ստեղծում, պատճենում, միացում, համեմատում և
  ոչնչացում,
- դինամիկ միաչափ զանգվածների ստեղծում, ոչնչացում և տարրերի հասցեավորում,
- ստանդարտ ներմուծում/արտածում,
- `NUM`, `STR` և `LEN` լեզվական builtin-ների runtime մասը,
- `avium_sqr` թվային public C helper-ը,
- runtime սխալների հայտնաբերում և ազդարարում։

Runtime-ը **չի** անում հետևյալը.

- չի ստուգում անունները, տեսանելիությունը կամ տիպերը. դա semantic-ի
  գործն է,
- չի որոշում ծրագրի իմաստը կամ կառավարման հոսքը,
- չի կրկնում codegen-ի lowering-ը,
- չի տրամադրում garbage collector կամ reference counting,
- չի ապահովում բազմահոսքային անվտանգություն,
- չի ներառում Կեռասի ստանդարտ գրադարան կամ ֆայլային I/O։

## 2. Կախվածություններ և կառուցում

- Լեզուն՝ C17, առանց կոմպիլյատորին հատուկ extension-ների
  (`_Noreturn`-ը C11-ից է)։
- Կախվածություններ՝ C standard library (`malloc`, `realloc`, `free`,
  `memcpy`, `memcmp`, `strtod`, `snprintf`, `fgetc`, `fwrite`, `fprintf`,
  `fflush`, `exit`), `math.h` (`sqrt`), `errno`։
- Թեստային build-ը պարտադիր է `-Wall -Wextra -Wpedantic -Werror`-ով։
- Runtime-ը and codegen-ը **ՊԱՐՏԱՎՈՐ Է** կոմպիլացվեն նույն target-ի
  համար, քանի որ `avium_text`-ի layout-ը և C ABI-ն պետք է
  համընկնեն։
- `AVIUM_SANITIZE=address,undefined`-ով build-ը պարտադիր է
  ownership-ի փոփոխությունների համար։

## 3. ABI-ի ընդհանուր պայմանագիրը

1. Բոլոր public ֆունկցիաները **ՊԱՐՏԱՎՈՐ Է** ունենան C ABI և
   հայտարարվեն `runtime/include/*.h`-ում։ LLVM հայտարարությունները
   գտնվում են `RuntimeAbi`-ում։
2. `avium_text`-ը **ՉՊԵՏՔ Է** փոխանցվի կամ վերադարձվի արժեքով։
   Նոր տեքստը գրվում է առաջին `avium_text* result` պարամետրով։
3. Միայն կարդացվող տեքստը փոխանցվում է `const avium_text*`-ով։
4. Ownership փոխանցող/փոփոխող գործողությունը ստանում է `avium_text*`։
5. Բոլոր input/result ցուցիչները **ՊԱՐՏԱՎՈՐ Է** լինեն վավեր և ոչ
   `NULL`, եթե ֆունկցիան բացահայտորեն null-safe չէ։
6. Result storage-ը **ՊԱՐՏԱՎՈՐ Է** լինի գրելի և դեռ ownership
   չունեցող, երբ ֆունկցիան այն լրացնում է որպես նոր արժեք։
7. Result-ը **ՉՊԵՏՔ Է** համընկնի նույն կանչի input հասցեներից
   որևէ մեկի հետ, բացառությամբ այն ֆունկցիաների, որոնք բացահայտ
   վավերացնում են self-assignment-ը (`avium_text_copy_assign`,
   `avium_text_move_assign`)։ Խախտումը runtime սխալ է կամ
   undefined behavior՝ ըստ ֆունկցիայի։
8. Թեքստային `data`-ն **ՊԱՐՏԱՎՈՐ Է** ցույց տա `length` բայթի և
   ավարտվի լրացուցիչ `'\0'`-ով։ Բոլոր գործողությունները հիմնվում են
   `length`-ի վրա, ոչ `strlen`-ի։
9. `length`-ը բայթերի քանակն է, ոչ նիշերի կամ Unicode code point-ների
   քանակը։ Runtime-ը չի վերծանում UTF-8-ը։
10. `REAL`-ը IEEE 754 `double` է. `NaN`, `±inf`, `-0.0` վարքը
    պահպանվում է։ `BOOL`-ը C `bool` է՝ `false`/`true`։
11. Runtime-ը **ՉՊԵՏՔ Է** ենթադրի, որ `avium_text`-ը կամ
    `avium_array`-ը պատճենվում են արժեքով. descriptor-ի պատճենումը
    չի կրկնապատկում ownership-ը։
12. `line` պարամետրերը **ՊԱՐՏԱՎՈՐ Է** լինեն `uint32_t`, իսկ
    `avium_text_compare`-ի արդյունքը՝ `int32_t`։ Այս տիպերը ֆիքսված
    32-բիթանոց են և պետք է համապատասխանեն LLVM-ի `i32`-ին։

## 4. `avium_text`-ի ներկայացումը

```c
typedef struct _avium_text {
    const char* data;
    size_t length;
    bool owned;
} avium_text;
```

| Դաշտ | Իմաստ |
|---|---|
| `data` | `length` բայթի հասցե, NUL-ավարտված |
| `length` | բայթերի քանակը |
| `owned` | `true`՝ `data`-ն պատկանում է արժեքին և պետք է ազատվի |

Պահանջներ.

1. `owned == true`-ի դեպքում `data`-ն **ՊԱՐՏԱՎՈՐ Է** ազատվի
   `avium_text_destroy`-ով ճիշտ մեկ անգամ։
2. `owned == false`-ի դեպքում runtime-ը **ՉՊԵՏՔ Է** ազատի `data`-ն։
3. Դատարկ տեքստը ներկայացվում է `data == ""`, `length == 0`,
   `owned == false` արժեքով կամ համարժեք վավեր ցուցիչով։
4. `data == NULL` թույլատրված է միայն `length == 0`-ի դեպքում, և
   անգամ այդ դեպքում նոր տեքստ ստեղծելիս արդյունքը պետք է ունենա
   վավեր NUL-ավարտված buffer։
5. Struct-ը **ՉՊԵՏՔ Է** լինի packed կամ ձեռքով padding-ով. layout-ը
   համընկնում է LLVM-ի `%avium.text`-ի հետ։

## 5. Տեքստային գործողությունները

### 5.1. `avium_text_create`

```c
void avium_text_create(avium_text* result, const char* data, size_t length,
    uint32_t line);
```

**Նախապայմաններ.** `result != NULL`; `length == 0` կամ `data != NULL`;
`length != SIZE_MAX`; `result`-ը չի alias-ում `data`-ն։

**Հետպայմաններ.** Հաջողության դեպքում `result`-ը պարունակում է նոր
`owned == true` տեքստ՝ `length` բայթով և NUL-ավարտվածությամբ։
`data`-ն չի փոփոխվում։

**Սխալներ.** `result == NULL`, `length > 0 && data == NULL`,
`length == SIZE_MAX`, `malloc`-ի ձախողում. բոլորը՝ runtime սխալ։

### 5.2. `avium_text_copy`

```c
void avium_text_copy(avium_text* result, const avium_text* value,
    uint32_t line);
```

**Նախապայմաններ.** `result != NULL`, `value != NULL`,
`result != value`։

**Հետպայմաններ.** `result`-ը ստանում է `value`-ի անկախ, owned
պատճենը։ `value`-ն անփոփոխ է։

**Սխալներ.** Դատարկ ցուցիչ, self-copy, allocation-ի ձախողում։

### 5.3. `avium_text_copy_assign`

```c
void avium_text_copy_assign(avium_text* target, const avium_text* source,
    uint32_t line);
```

**Նախապայմաններ.** `target != NULL`, `source != NULL`։

**Հետպայմաններ.**

- `target == source`՝ no-op, ոչինչ չի փոխվում։
- Հակառակ դեպքում՝ նախ ոչնչացվում է `target`-ի հին արժեքը, ապա
  `source`-ից ստեղծվում է նոր owned պատճեն։ `source`-ը մնում է
  անփոփոխ։

**Սխալներ.** Դատարկ ցուցիչ, allocation-ի ձախողում։ Self-assignment-ը
սխալ չէ։

### 5.4. `avium_text_destroy`

```c
void avium_text_destroy(avium_text* value);
```

**Նախապայմաններ.** Չկան. `NULL`-ը թույլատրված է։

**Հետպայմաններ.**

- `NULL`՝ no-op։
- `owned == true`՝ `data`-ն ազատվում է։
- `owned == false`՝ `data`-ն չի ազատվում։
- Ամեն դեպքում `*value`-ն դառնում է դատարկ, borrowed տեքստ։
- Կրկնվող կանչը անվտանգ է (երկրորդը no-op է)։

### 5.5. `avium_text_move_assign`

```c
void avium_text_move_assign(avium_text* target, avium_text* source);
```

**Նախապայմաններ.** `target`/`source`-ը կարող են `NULL` լինել. ֆունկցիան
null-safe է։

**Հետպայմաններ.**

- `target == NULL`, `source == NULL` կամ `target == source`՝ no-op։
- Հակառակ դեպքում՝ `target`-ի հին արժեքը ոչնչացվում է, `target`-ը
  ստանում է `source`-ի արժեքը, `source`-ը դառնում է դատարկ borrowed
  տեքստ։ Ownership-ը տեղափոխվում է, ոչ պատճենվում։

### 5.6. `avium_text_concat`

```c
void avium_text_concat(avium_text* result, const avium_text* left,
    const avium_text* right, uint32_t line);
```

**Նախապայմաններ.** `result`, `left`, `right` ոչ `NULL`;
`result != left`, `result != right`։

**Հետպայմաններ.** `result`-ը ստանում է `left`-ի և `right`-ի
միացումը՝ նոր owned տեքստ, NUL-ավարտված։

**Սխալներ.** Դատարկ ցուցիչ, result-ի alias, երկարությունների
գումարման overflow, `length == SIZE_MAX`, allocation-ի ձախողում։

### 5.7. `avium_text_compare`

```c
int32_t avium_text_compare(const avium_text* left, const avium_text* right);
```

**Նախապայմաններ.** `left != NULL`, `right != NULL`։ Ֆունկցիան չի
ստուգում null-ը։

**Հետպայմաններ.** Վերադարձնում է.

- `< 0`, եթե `left`-ը բառարանագրորեն փոքր է,
- `0`, եթե հավասար են,
- `> 0`, եթե մեծ է։

Համեմատությունը բայթային է (`memcmp`-ի իմաստով)՝ սկզբում ընդհանուր
երկարության վրա, ապա կարճը համարվում է փոքր։ Unicode-ի նորմալացում
կամ locale-ային համեմատություն չկա։ Վերադարձի կոնկրետ արժեքը
կարևոր չէ, միայն նշանը։

### 5.8. `avium_text_length`

```c
double avium_text_length(const avium_text* value);
```

**Նախապայման.** `value != NULL`։

**Հետպայման.** Վերադարձնում է `value->length`-ը որպես `double`։
Մեծ երկարությունները կարող են կորցնել ճշգրտությունը `double`-ում,
բայց մինչև 2^53 ճշգրիտ են։

## 6. `STR`, `NUM` և `SQR`

### 6.1. `avium_str`

```c
void avium_str(avium_text* result, double value, uint32_t line);
```

- `REAL` արժեքը ձևափոխում է տեքստի `"%.17g"` ձևաչափով։
- Արդյունքը owned է և NUL-ավարտված։
- `NaN`, `±inf`, `-0.0`-ն արտածվում են C գրադարանի `printf`-ի
  համապատասխան ձևով (`nan`, `inf`, `-inf`, `-0`)։
- `result == NULL` կամ allocation-ի ձախողումը runtime սխալ է։

### 6.2. `avium_str_bool`

```c
void avium_str_bool(avium_text* result, bool value, uint32_t line);
```

- `true` → `"TRUE"`, `false` → `"FALSE"`։
- Արդյունքը owned է, ստեղծվում է `avium_text_create`-ով։

### 6.3. `avium_num`

```c
double avium_num(const avium_text* value, uint32_t line);
```

- Վերցնում է տեքստի պատճենը և կանչում C `strtod`։
- **Ներկա նորմատիվ պայմանագիրն** է. ամբողջ տեքստը, բացի սկզբի և
  վերջի բացատանիշերից, պետք է լինի մեկ վավեր թվային ներկայացում,
  ամբողջությամբ սպառված, առանց `ERANGE`-ի։
- Ընդունվում են նաև `inf`, `infinity`, `nan`՝ առանց ռեգիստրի
  զգայունության, քանի որ `strtod`-ը դրանք ընդունում է։
- **Բաց հարց.** `strtod`-ը կարող է ընդունել նաև hexadecimal
  floating-point ձևեր (`0x1p3`)՝ կախված C գրադարանից։ Եթե լեզուն
  պետք է խստորեն տասնորդական լինի, պետք է փոխել և՛ runtime-ը, և՛
  թեստերը, և՛ այս պարբերությունը։
- Դատարկ, միայն բացատանիշեր, մասամբ կարդացված, `ERANGE`-ով
  ավարտվող կամ անվավեր արժեքը runtime սխալ է։
- `value == NULL`-ը runtime սխալ է։

### 6.4. `avium_sqr`

```c
double avium_sqr(double value, uint32_t line);
```

- `value < 0.0` (ներառյալ `-inf`)՝ runtime սխալ։
- `NaN` → `NaN` (քանի որ `NaN < 0` կեղծ է)։
- `+inf` → `+inf`։
- `-0.0` → `-0.0` (նշանը պահպանվում է)։
- Այլ դեպքում՝ `sqrt(value)`։

## 7. Զանգվածները

### 7.1. Ներկայացումը

```c
typedef enum {
    AVIUM_ARRAY_TEXT,
    AVIUM_ARRAY_REAL,
    AVIUM_ARRAY_BOOL
} avium_element_type;

typedef struct _avium_array avium_array; // opaque
```

Ներքին descriptor-ը պարունակում է.

- տարրի տիպը (`avium_element_type`),
- տարրերի buffer-ի ցուցիչը,
- տարրերի քանակը (`size_t`)։

Դաշտերը public չեն. codegen-ը աշխատում է միայն accessor-ներով։

Պահանջներ.

1. Զանգվածները միաչափ են, զրոյից սկսվող ինդեքսներով։
2. Զանգվածը փոխանցվում է հղումով. ենթածրագրում կատարված փոփոխությունը
   տեսանելի է կանչողին։
3. Descriptor-ն ունի **մեկ** սեփականատեր. պատճենումը չի
   կրկնապատկում buffer-ի ownership-ը։
4. `avium_array_destroy`-ը ոչնչացնում է descriptor-ը և buffer-ը։
   `TEXT` զանգվածի դեպքում նախ ոչնչացնում է բոլոր տարրերի owned
   տեքստերը։

### 7.2. `avium_array_create`

```c
avium_array* avium_array_create(avium_element_type type, double length,
    uint32_t line);
```

Պահանջներ.

1. `type`-ը **ՊԱՐՏԱՎՈՐ Է** լինի երեքից մեկը. անհայտը runtime սխալ է։
2. `length`-ը **ՊԱՐՏԱՎՈՐ Է** լինի վերջավոր և դրական։ Տարրերի քանակը
   որոշվում է `trunc(length)` ամբողջ մասով, որը պետք է լինի առնվազն `1`
   և ոչ ավելի քան `2^DBL_MANT_DIG` (2^53 `double`-ի համար)։
3. `trunc(length)`-ը **ՊԱՐՏԱՎՈՐ Է** ներկայացվի `size_t`-ով և չառաջացնի
   `count * element_size` overflow։
4. Buffer-ը **ՊԱՐՏԱՎՈՐ Է** զրոյացվի (`calloc`). `REAL`-ը ստանում է
   `0.0`, `BOOL`-ը՝ `false`։
5. `TEXT` զանգվածի բոլոր տարրերը **ՊԱՐՏԱՎՈՐ Է** սկզբնավորվեն դատարկ,
   չսեփականացված տեքստով, որպեսզի հետագա move-assign-ը անվտանգ լինի։
6. `NaN`/`inf` չափը, զրո կամ բացասական ամբողջ մասը, չափից մեծը
   և allocation-ի ձախողումը **ՊԱՐՏԱՎՈՐ Է** ավարտվեն runtime սխալով։
   `2.5`-ի նման դրական կոտորակային չափը վավեր է և տալիս է 2 տարր։
7. Հաջողության դեպքում վերադարձվում է վավեր descriptor և
   `trunc(length)` տարր։

### 7.3. `avium_array_destroy`

```c
void avium_array_destroy(avium_array* array);
```

- `NULL`՝ no-op։
- `TEXT` զանգվածի համար նախ ոչնչացնում է բոլոր տարրերը
  `avium_text_destroy`-ով, ապա ազատում buffer-ը և descriptor-ը։
- `REAL`/`BOOL` զանգվածների համար տարրերի լրացուցիչ destructor չկա։

### 7.4. `avium_array_length`

```c
double avium_array_length(const avium_array* array, uint32_t line);
```

- `array == NULL`՝ runtime սխալ։
- Վերադարձնում է տարրերի քանակը որպես `double`։

### 7.5. Տարրի հասցեն

```c
avium_text* avium_text_array_at(avium_array* array, double index,
    uint32_t line);
double* avium_real_array_at(avium_array* array, double index,
    uint32_t line);
bool* avium_bool_array_at(avium_array* array, double index,
    uint32_t line);
```

Պահանջներ.

1. `array == NULL`՝ runtime սխալ։
2. Descriptor-ի տիպը **ՊԱՐՏԱՎՈՐ Է** համապատասխանի ֆունկցիայի
   սպասվող տիպին. անհամապատասխանությունը runtime սխալ է։
3. `index`-ը **ՊԱՐՏԱՎՈՐ Է** լինի վերջավոր և ամբողջ
   (`trunc(index) == index`)։
4. `0 <= index < length`-ը **ՊԱՐՏԱՎՈՐ Է** պահպանվի. հակառակ դեպքում՝
   runtime սխալ։
5. Վերադարձվող ցուցիչը ցույց է տալիս տարրի storage-ին և վավեր է
   մինչև descriptor-ի ոչնչացումը կամ buffer-ի փոխարինումը։
6. `TEXT` տարրի ցուցիչը `avium_text*` է, ոչ `const`; ընթերցողը
   պարտավոր է չփոխել առանց copy/move-assign-ի։

## 8. I/O

### 8.1. `avium_print`

```c
void avium_print(const avium_text* value, uint32_t line);
```

- `value == NULL`՝ runtime սխալ։
- Գրում է `value->length` բայթը `stdout`-ին, ապա ուղիղ մեկ `'\n'`։
- `fflush(stdout)`-ը պարտադիր է. ձախողումը runtime սխալ է։
- Դատարկ տեքստը տպում է միայն նոր տող։

### 8.2. `avium_print_real`, `avium_print_bool`

```c
void avium_print_real(double value, uint32_t line);
void avium_print_bool(bool value, uint32_t line);
```

- `REAL`-ը տպում է `"%.17g"`-ով, `BOOL`-ը՝ `TRUE`/`FALSE`։
- Երկուսն էլ ավարտում են մեկ նոր տողով և flush-ով։
- Ներկա լեզվի `Print`-ը դրանք **ՉԻ** օգտագործում. պահվում են
  ապագա overload-ի կամ ուղղակի C օգտագործման համար։
- Այս ֆունկցիաները **ՉԵՆ** մտնում `RuntimeAbi`-ի ներկա հայտարարությունների
  մեջ։

### 8.3. `avium_input`

```c
void avium_input(avium_text* result, uint32_t line);
```

Պահանջներ.

1. `result == NULL`՝ runtime սխալ։
2. Կարդում է `stdin`-ից մինչև `'\n'` կամ EOF. նոր տողը չի
   ներառվում արդյունքում։
3. Buffer-ը **ՊԱՐՏԱՎՈՐ Է** աճի դինամիկ. սկզբնական capacity-ն 64 է,
   աճը՝ կրկնապատկում՝ overflow-ի ստուգմամբ։
4. Windows-ի `\r\n`-ի դեպքում **ՊԱՐՏԱՎՈՐ Է** հեռացվի վերջին `'\r'`-ը։
5. EOF-ը առանց կարդացված բայթերի **ՊԱՐՏԱՎՈՐ Է** համարվի դատարկ
   տող. արդյունքը owned դատարկ տեքստ է։
6. `ferror(stdin)`-ը, allocation-ի ձախողումը և երկարության overflow-ը
   runtime սխալ են։
7. Արդյունքը **ՊԱՐՏԱՎՈՐ Է** լինի owned, NUL-ավարտված և պահպանի
   ներսի `'\0'` բայթերը՝ որպես սովորական byte (length-ը՝ ճիշտ)։
8. Runtime-ը **ՉՊԵՏՔ Է** խառնի ախտորոշումները stdout-ի հետ. սխալները
   գրվում են `stderr`-ին։

## 9. Runtime սխալները

```c
_Noreturn void avium_runtime_error(uint32_t line, const char* message);
```

- Տպում է `stderr`-ին `line: message\n` ձևով։
- Ավարտում է գործընթացը `EXIT_FAILURE`-ով։
- Չի վերադառնում, չի քանդում stack-ը, չի ազատում ռեսուրսները։
- `message == NULL`-ը ծրագրավորողի սխալ է և undefined behavior է
  `fprintf`-ի համար. բոլոր կանչերը պարտավոր են փոխանցել վավեր
  հաստատուն լար։
- Սխալի հաղորդագրությունները **ՊԵՏՔ Է** լինեն հայերեն և նշեն
  պատճառը։
- Սխալից հետո ծրագիրը **ՉՊԵՏՔ Է** շարունակվի այնպիսի վիճակում,
  որը կթվա հաջող կատարում։

Պարտադիր սխալների կատեգորիաները.

- allocation-ի ձախողում,
- երկարության/չափի overflow,
- անվավեր զանգվածի չափ,
- դատարկ/անվավեր descriptor,
- զանգվածի տիպի անհամապատասխանություն,
- ոչ ամբողջ կամ սահմաններից դուրս ինդեքս,
- անվավեր `NUM` մուտք,
- `SQR`-ի բացասական արգումենտ,
- stdin/stdout-ի I/O սխալ։

## 10. Ownership-ի և կյանքի տևողության կանոնները

1. `avium_text_create`, `avium_text_copy`, `avium_text_concat`,
   `avium_str`, `avium_str_bool`, `avium_input` ստեղծում են owned
   արժեք։
2. `owned` տեքստը **ՊԱՐՏԱՎՈՐ Է** ոչնչացվի ճիշտ մեկ անգամ։
3. `copy_assign`-ը պահպանում է source-ը և փոխարինում target-ը։
4. `move_assign`-ը փոխանցում է ownership-ը և source-ը դարձնում
   դատարկ borrowed։
5. `destroy`-ը null-safe է և idempotent՝ երկրորդ կանչը no-op է։
6. `TEXT` զանգվածի տարրերի վերագրումը **ՊԱՐՏԱՎՈՐ Է** նախ ոչնչացնի
   հին արժեքը, ապա copy/move-assign-ի։
7. Զանգվածի descriptor-ը **ՉՊԵՏՔ Է** ոչնչացվի երկու անգամ կամ
   պատճենվի որպես սեփականատեր։
8. Runtime-ը **ՉՊԵՏՔ Է** ազատի borrowed տեքստի `data`-ն։

## 11. Բազմահոսքայնություն և պորտաբիլություն

- Runtime-ը **ՉԻ** երաշխավորում thread safety։ Մեկ `avium_text`-ի կամ
  `avium_array`-ի զուգահեռ մուտքը տվյալների մրցավազք է։
- C `malloc`/`stdio`-ն կարող են լինել thread-safe՝ կախված
  իրականացումից, բայց դա չի դարձնում runtime API-ն thread-safe։
- `double`-ը **ՊԱՐՏԱՎՈՐ Է** համապատասխանի IEEE 754-ին այն
  target-ներում, որոնք աջակցվում են։ Այլ target-ը պահանջում է
  վերանայում։
- `size_t`-ի և pointer-ի լայնությունները, C `bool`-ի storage-ը և
  struct layout-ը **ՊԱՐՏԱՎՈՐ Է** հաստատվեն ABI թեստով, ոչ
  ենթադրությամբ։
- Runtime-ը **ՊԱՐՏԱՎՈՐ Է** կոմպիլացվի առանց UB-ի՝
  `-fsanitize=address,undefined`-ով։

## 12. Ինվարիանտներ

- `avium_text_destroy`-ից հետո ցանկացած վավեր `avium_text` դատարկ
  borrowed է։
- `avium_text_move_assign`-ից հետո source-ը դատարկ borrowed է, իսկ
  target-ը՝ նախկին source-ի արժեքը։
- `avium_text_copy_assign`-ից հետո target-ը և source-ը անկախ են։
- `avium_text_concat`-ի արդյունքի `length == left->length + right->length`։
- `avium_str`-ի արդյունքը NUL-ավարտված է և owned։
- `avium_array_create`-ի բոլոր տարրերը սկզբնավորված են. `TEXT`-ը՝
  դատարկ borrowed, `REAL`-ը՝ `0.0`, `BOOL`-ը՝ `false`։
- `avium_array_destroy`-ից հետո descriptor-ը և buffer-ը ազատված են,
  և այլևս չեն օգտագործվում։
- `avium_array_length`-ը չի փոխում descriptor-ը։
- Runtime սխալից հետո process-ը չի վերադառնում։

## 13. Ճշտության չափանիշներ

### 13.1. Ֆունկցիոնալ

1. Բոլոր public ֆունկցիաները հասանելի են C ABI-ով և ունեն սահմանված
   ownership պայմանագիր։
2. `BOOL`, `REAL`, `TEXT` արժեքները և երեք զանգվածները կարող են
   ստեղծվել, օգտագործվել և ոչնչացվել առանց leak/double-free-ի։
3. Սխալ ինդեքսը, չափը, տիպի mismatch-ը, overflow-ը և անվավեր
   `NUM`-ը կանխատեսելիորեն ավարտում են ծրագիրը։
4. `Print`/`Input`-ը համապատասխանում են լեզվի սահմանմանը։
5. `STR`/`NUM`/`SQR`/`LEN`-ը տալիս են ճիշտ արժեքներ և եզրային
   վարք (դատարկ տեքստ, `NaN`, `inf`, `-0`, self-assignment)։
6. Runtime-ի արտածումը դետերմինիստական է՝ բացի I/O-ից։

### 13.2. Թեստերի մատրից

| Թեստ | Ինչ է ստուգվում |
|---|---|
| `abi_test.c` | C ABI layout, `%avium.text` offset/size/alignment |
| `texts_test.c` | create/copy/copy_assign/destroy/move/concat/compare/empty/self |
| `arrays_test.c` | create/zero-init/TEXT overwrite/destroy/սահմաններ |
| `numbers_test.c` | `SQR`, բացասական, `-0`, `NaN`, `inf` |
| `io_test.c` | `Print`, `Input` CRLF/EOF, `NUM`, `STR` |
| `errors_test.c` | առանձին process, non-zero exit, stderr |

Լրացուցիչ պարտադիր դեպքեր.

- `avium_text_create(NULL data, 0)` հաջող է. `NULL data, >0`՝ սխալ։
- `avium_text_copy_assign(target, target)` no-op է։
- `avium_text_move_assign(NULL, x)`, `(x, NULL)`, `(x, x)` no-op են։
- `avium_text_destroy(NULL)` և կրկնվող destroy՝ անվտանգ։
- `avium_text_compare` դատարկ և տարբեր երկարության տեքստեր։
- `NUM`՝ բացատանիշեր, մասնակի, դատարկ, overflow, `inf`/`nan`։
- Զանգվածի `NaN`/`inf`/1-ից փոքր/զրո ամբողջ մասով չափերը, ինչպես նաև
  `2.5 → 2` truncation-ը։
- Ինդեքս՝ բացասական, `length`, ոչ ամբողջ, `NaN`։
- `TEXT` զանգվածի տարրի overwrite և destroy։
- `Input`՝ EOF առանց տվյալի, CRLF, երկար տող, embedded NUL։

### 13.3. Ընդունման ստուգում

```sh
ctest --test-dir build --output-on-failure
cmake -S . -B build-asan -DAVIUM_SANITIZE=address,undefined
cmake --build build-asan --target avium-runtime-tests
ctest --test-dir build-asan -R avium.runtime --output-on-failure
```

## 14. Ընթացիկ վիճակը և բացերը

Իրականացված է.

- տեքստերի ամբողջ API-ն՝ ներառյալ `copy_assign`-ը,
- երեք տեսակի զանգվածները և տիպային accessor-ները,
- `Print`/`Input`/`NUM`/`STR`/`STR(BOOL)`/`SQR`/`LEN`,
- runtime սխալների `stderr` + `EXIT_FAILURE` քաղաքականությունը,
- C ABI թեստը և առանձին runtime թեստերը,
- ASan/LSan-ով ստուգման հնարավորությունը։

Բացեր և որոշումներ.

1. `avium_print_real`/`avium_print_bool`-ը public են, բայց ներկա
   codegen-ը չի օգտագործում։ Դրանք պահվում են ապագա `Print` overload-ի
   համար. որոշումը պետք է վերջնականացվի։
2. `NUM`-ի քերականությունը հիմնված է `strtod`-ի վրա և կարող է
   ընդունել hexadecimal ձևեր։ Եթե լեզուն պահանջում է խիստ
   տասնորդական, անհրաժեշտ է նոր parser և թեստեր։
3. Runtime-ի public ABI-ի versioning չկա։ Անհամատեղելի
   փոփոխությունները կարող են լուռ կոտրել հին object-ները։
4. Սխալի exit code-ը միշտ `EXIT_FAILURE` է. առանձին կոդեր կամ
   stack trace չկան։
5. `avium_text_compare`-ը և `avium_text_length`-ը չեն ստուգում
   `NULL`-ը. դա փաստաթղթավորված նախապայման է, ոչ թերություն, բայց
   codegen-ը պարտավոր է չփոխանցել `NULL`։
6. Runtime-ը չի աջակցում UTF-8-ի վավերացմանը կամ նիշային
   ինդեքսավորմանը. `LEN(TEXT)`-ը բայթեր է հաշվում։

## 15. Հղումներ

- [`runtime/design.md`](../runtime/design.md) — նախագծային պայմանագիրը
- [`09-runtimeabi-spec.md`](09-runtimeabi-spec.md) — LLVM հայտարարությունները
- [`10-ircodegen-spec.md`](10-ircodegen-spec.md) — runtime-ի կանչերը
- [`00-language.md`](00-language.md) — builtin-ների լեզվական իմաստը
