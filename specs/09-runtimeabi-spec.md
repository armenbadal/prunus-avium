# Runtime ABI մոդուլի սպեցիֆիկացիա

**Կարգավիճակ՝** ամբողջական
**Իրականացման կարգ՝** 09
**Սկզբնաղբյուր՝** `src/runtimeabi.hxx`, `src/runtimeabi.cxx`
**Թեստեր՝** `tests/runtimeabi_test.cxx`, `tests/runtime_abi_probe.c`
**Նորմատիվ հիմք՝** [`08-runtime-spec.md`](08-runtime-spec.md),
[`runtime/design.md`](../runtime/design.md) բաժին 2–3

## 1. Նպատակը և սահմանը

`RuntimeAbi`-ն LLVM module-ում սահմանում է այն ամեն ինչը, ինչ codegen-ը
պետք է իմանա `avium-runtime` C գրադարանի հետ խոսելու համար.

- `%avium.text` named struct-ի layout-ը,
- `size_t`-ի և C `bool`-ի համապատասխան LLVM տիպերը,
- բոլոր public runtime ֆունկցիաների ճշգրիտ LLVM հայտարարությունները։

Մոդուլը **չի** անում հետևյալը.

- չի իրականացնում runtime ֆունկցիաները,
- չի կանչում դրանք,
- չի որոշում ownership-ի քաղաքականությունը (դա codegen-ի և
  runtime-ի պայմանագիրն է),
- չի ստեղծում object file կամ link,
- չի ստուգում runtime արժեքների վավերականությունը։

## 2. Կախվածություններ և կարգը

```text
llvm::Module
    │  target triple + DataLayout  (IRCodeGen::configureTarget)
    ▼
RuntimeAbi(module)
    ├── %avium.text = type { ptr, iN, i8 }
    └── external declarations
```

Պահանջներ.

1. `RuntimeAbi`-ն **ՊԱՐՏԱՎՈՐ Է** ստեղծվի միայն այն բանից հետո, երբ
   module-ը ստացել է target triple-ը և `DataLayout`-ը, որովհետև
   `size_t`-ի լայնությունը վերցվում է `DataLayout`-ից։
2. `RuntimeAbi`-ն **ՊԱՐՏԱՎՈՐ Է** ստեղծվի մեկ անգամ մեկ module-ի համար։
3. Բոլոր հայտարարությունները **ՊԱՐՏԱՎՈՐ Է** լինեն `ExternalLinkage`-ով և
   առանց մարմնի. դրանք կլուծվեն link-ի պահին `avium-runtime`-ից։
4. Անունները **ՊԱՐՏԱՎՈՐ Է** ճշտիվ համընկնեն `runtime/include/*.h`-ի
   C անուններին. ոչ prefix, ոչ mangling։

## 3. `%avium.text`-ի layout-ը

```llvm
%avium.text = type { ptr, iN, i8 }
```

| Ինդեքս | Դաշտ | LLVM տիպ | Բացատրություն |
|---|---|---|---|
| 0 | `data` | `ptr` | բայթերի հասցե, NUL-ավարտված |
| 1 | `length` | `iN` | `size_t`-ի լայնություն |
| 2 | `owned` | `i8` | C `bool`-ի storage-ը՝ 1 բայթ |

Պահանջներ.

1. Struct-ը **ՊԱՐՏԱՎՈՐ Է** լինի named, ոչ packed, առանց ձեռքով
   ավելացված padding-ի։
2. `iN`-ը **ՊԱՐՏԱՎՈՐ Է** լինի `DataLayout::getIntPtrType`-ի
   արդյունքը, որը թիրախի C ABI-ի `size_t`-ի լայնությունն է։
3. `owned`-ը **ՊԱՐՏԱՎՈՐ Է** լինի `i8`, ոչ `i1`, քանի որ C `bool`-ի
   memory ներկայացումը մեկ բայթ է։
4. Դաշտերի հասցեն **ՊԱՐՏԱՎՈՐ Է** ստացվի typed GEP-ով. չի
   թույլատրվում ձեռքով offset հաշվարկ։
5. Struct-ի չափը, alignment-ը և offset-ները **ՊԱՐՏԱՎՈՐ Է**
   համընկնեն C `avium_text`-ի հետ. դա հաստատվում է ABI թեստով։
6. Struct-ը **ՉՊԵՏՔ Է** փոխանցվի կամ վերադարձվի LLVM value-ով.
   բոլոր runtime ֆունկցիաները ստանում են `ptr`։

## 4. Codegen-ի runtime ֆունկցիաների ամբողջական աղյուսակը

`line`-ը `uint32_t` է (`i32`), `avium_text_compare`-ի արդյունքը՝ `int32_t`
(`i32`), `size_t`-ը՝ `iN`, `bool`-ը՝ `i1`, `REAL`-ը՝ `double`։

### 4.1. Տեքստեր

| LLVM անուն | Վերադարձ | Պարամետրեր | Նշում |
|---|---|---|---|
| `avium_text_create` | `void` | `(ptr result, ptr data, iN length, i32 line)` | նոր owned text |
| `avium_text_copy` | `void` | `(ptr result, ptr value, i32 line)` | պատճենում |
| `avium_text_copy_assign` | `void` | `(ptr target, ptr source, i32 line)` | self-safe փոխարինում |
| `avium_text_destroy` | `void` | `(ptr value)` | null-safe, անսխալ |
| `avium_text_move_assign` | `void` | `(ptr target, ptr source)` | ownership-ի տեղափոխում |
| `avium_text_concat` | `void` | `(ptr result, ptr left, ptr right, i32 line)` | նոր owned text |
| `avium_text_compare` | `i32` | `(ptr left, ptr right)` | `<0`, `0`, `>0` |
| `avium_str` | `void` | `(ptr result, double value, i32 line)` | `REAL` → `TEXT` |
| `avium_str_bool` | `void` | `(ptr result, i1 value, i32 line)` | `BOOL` → `TEXT`; `value`-ն՝ ZExt |
| `avium_num` | `double` | `(ptr value, i32 line)` | `TEXT` → `REAL` |
| `avium_text_length` | `double` | `(ptr value)` | բայթերի քանակը՝ `REAL` |

### 4.2. Զանգվածներ

| LLVM անուն | Վերադարձ | Պարամետրեր | Նշում |
|---|---|---|---|
| `avium_array_create` | `ptr` | `(i32 type, double length, i32 line)` | `type`-ը՝ `avium_element_type` enum |
| `avium_array_destroy` | `void` | `(ptr array)` | null-safe |
| `avium_array_length` | `double` | `(ptr array, i32 line)` | տարրերի քանակը |
| `avium_text_array_at` | `ptr` | `(ptr array, double index, i32 line)` | `avium_text*` |
| `avium_real_array_at` | `ptr` | `(ptr array, double index, i32 line)` | `double*` |
| `avium_bool_array_at` | `ptr` | `(ptr array, double index, i32 line)` | `bool*` (i8 storage) |

`avium_element_type`-ի արժեքները (C enum-ի հերթականությամբ).

| Անուն | Արժեք |
|---|---|
| `AVIUM_ARRAY_TEXT` | 0 |
| `AVIUM_ARRAY_REAL` | 1 |
| `AVIUM_ARRAY_BOOL` | 2 |

Պահանջ. codegen-ը **ՊԱՐՏԱՎՈՐ Է** օգտագործի այս արժեքները՝ առանց
ենթադրելու, որ enum-ի underlying type-ը այլ է։ `i32`-ը համապատասխանում է
ընթացիկ C ABI-ին. եթե target-ը փոխի `int`-ի լայնությունը, ABI թեստը
պետք է բացահայտի։

`BOOL` զանգվածի element-ի storage-ը **ՊԱՐՏԱՎՈՐ Է** լինի C `bool`
(մեկ բայթ)։ `avium_bool_array_at`-ը վերադարձնում է `bool*`, ոչ `i1*`։
Codegen-ը element-ը **ՊԱՐՏԱՎՈՐ Է** load/store անի `i8`-ով և փոխարկի
`i1`-ի (`icmp ne 0`/`zext`)։ ABI թեստը **ՊԱՐՏԱՎՈՐ Է** հաստատի
`sizeof(bool) == 1` պայմանը։

### 4.3. I/O և թվեր

| LLVM անուն | Վերադարձ | Պարամետրեր | Նշում |
|---|---|---|---|
| `avium_print` | `void` | `(ptr value, i32 line)` | `Print(TEXT)` |
| `avium_input` | `void` | `(ptr result, i32 line)` | `Input() AS TEXT` |

`avium_print_real`-ը և `avium_print_bool`-ը **ՉԵՆ** հայտարարվում
`RuntimeAbi`-ում, քանի որ ներկա `Print`-ը միայն `TEXT` է ընդունում։
Դրանք մնում են runtime-ի public ABI-ում ապագա overload-ի համար։

## 5. `RuntimeAbi`-ի դաշտերը

```cpp
struct RuntimeAbi {
    llvm::StructType* textType;
    llvm::IntegerType* sizeType;
    llvm::Function* textCreate;
    llvm::Function* textCopy;
    llvm::Function* textCopyAssign;
    llvm::Function* textDestroy;
    llvm::Function* textMoveAssign;
    llvm::Function* textConcat;
    llvm::Function* textCompare;
    llvm::Function* str;
    llvm::Function* strBool;
    llvm::Function* num;
    llvm::Function* textLength;
    llvm::Function* arrayCreate;
    llvm::Function* arrayDestroy;
    llvm::Function* arrayLength;
    llvm::Function* textArrayAt;
    llvm::Function* realArrayAt;
    llvm::Function* boolArrayAt;
    llvm::Function* print;
    llvm::Function* input;
};
```

Պահանջներ.

1. Բոլոր դաշտերը **ՊԱՐՏԱՎՈՐ Է** լրացվեն կոնստրուկտորում և ոչ
   `nullptr` լինեն։
2. `textType`-ը **ՊԱՐՏԱՎՈՐ Է** լինի module-ի `%avium.text` տիպը. եթե
   այն արդեն գոյություն ունի, օգտագործվում է նույնը, ոչ նոր
   կրկնօրինակ։
3. `sizeType`-ը **ՊԱՐՏԱՎՈՐ Է** լինի `getIntPtrType`-ի արդյունքը։
4. `strBool`-ի երկրորդ պարամետրի վրա **ՊԱՐՏԱՎՈՐ Է** ավելացվի
   `ZExt` attribute, քանի որ C ABI-ն `bool`-ը փոխանցում է
   զրոյով ընդլայնված։
5. `avium_text_compare`-ի վերադարձի տիպը **ՊԱՐՏԱՎՈՐ Է** լինի C
   `int32_t` (`i32`), քանի որ runtime-ի C ABI-ն օգտագործում է ֆիքսված
   լայնություն։
6. `line` պարամետրերի տիպը **ՊԱՐՏԱՎՈՐ Է** լինի C `uint32_t`
   (`i32`), քանի որ runtime-ի C ABI-ն օգտագործում է ֆիքսված լայնություն։
7. Նույն module-ի վրա կրկնակի կառուցումը **ՊԱՐՏԱՎՈՐ Է** լինի
   idempotent. Գոյություն ունեցող նույն ստորագրությամբ հայտարարությունները
   վերօգտագործվում են, և չեն ստեղծվում `.1`/`.2` կրկնօրինակներ։

## 6. Սխալների վարքը

`RuntimeAbi`-ն չի վերադարձնում `Error` և չի նետում բացառություն
նորմալ աշխատանքի ընթացքում։ Սխալի հնարավոր դեպքերը.

| Իրավիճակ | Պահանջվող վարք |
|---|---|
| Module-ը չունի DataLayout | Ծրագրավորողի սխալ. կանչողը պարտավոր է նախապես կարգավորել |
| Նույն անունով ֆունկցիա արդեն կա | Նույն ստորագրությամբ՝ վերօգտագործել գոյություն ունեցողը. տարբեր ստորագրությունը՝ պայմանագրի խախտում, ոչ նոր կրկնօրինակ |
| `textType`-ը կանչի պահին opaque է | Պետք է լրացնել body-ն, ոչ թողնել opaque |
| Target-ը չի աջակցվում | Դա IRCodeGen-ի `configureTarget`-ի սխալն է, ոչ RuntimeAbi-ինը |

`declareFunction`-ը նախ փնտրում է module-ում համանուն ֆունկցիա։ Եթե
ստորագրությունը համընկնում է, վերադարձնում է գոյություն ունեցողը, այլապես
համարում է դա մոդուլի/կանչողի պայմանագրի խախտում (ներքին `assert`)։
Այսպիսով `RuntimeAbi`-ի կրկնակի կառուցումը նույն module-ի վրա idempotent է
և չի ստեղծում `.1`/`.2` կրկնօրինակներ։ Այս վարքը ամրագրված է
`tests/runtimeabi_test.cxx`-ի «Runtime ABI construction is idempotent for one
module» թեստով։

## 7. Ինվարիանտներ

- `%avium.text`-ի body-ն ունի ուղիղ երեք դաշտ՝ ըստ աղյուսակ 3-ի։
- `%avium.text`-ը named է և ոչ packed։
- Բոլոր runtime հայտարարությունները external են և առանց body-ի։
- Ամեն հայտարարություն ունի ճշտիվ C անուն և ստորագրություն։
- `sizeType`-ը համապատասխանում է module-ի DataLayout-ին։
- `strBool`-ի `ZExt`-ը դրված է ճիշտ պարամետրի վրա։
- Կրկնակի `RuntimeAbi`-ն idempotent է. նույն module-ում չեն ստեղծվում
  `.1`/`.2` կրկնօրինակներ։

## 8. Ճշտության չափանիշներ

### 8.1. Ֆունկցիոնալ

1. Բոլոր codegen-ին անհրաժեշտ C ABI ֆունկցիաները հայտարարված են ճշտիվ անունով և
   ստորագրությամբ։
2. `%avium.text`-ի offset-ները, չափը և alignment-ը համընկնում են
   C-ի հետ։
3. `sizeType`-ը, `line`-ի և `compare`-ի լայնությունները համընկնում են
   C ABI-ին։
4. `RuntimeAbi`-ն չի ստեղծում կրկնօրինակ հայտարարություններ մեկ
   module-ում։
5. Module-ը, որը պարունակում է միայն RuntimeAbi-ի հայտարարությունները,
   անցնում է `llvm::verifyModule`-ով։

### 8.2. Թեստերի մատրից

| Դեպք | Ինչ է ստուգվում | Թեստ |
|---|---|---|
| `%avium.text` layout | offset, size, alignment | `runtimeabi_test.cxx` |
| Բոլոր entry point-ները | անուն և ստորագրություն | `runtimeabi_test.cxx` |
| `size_t` լայնություն | DataLayout-ի հետ համապատասխանություն | `runtimeabi_test.cxx` |
| `bool` storage | `i8` `owned` | `runtimeabi_test.cxx` |
| `strBool` ZExt | attribute | `runtimeabi_test.cxx` |
| Կրկնակի RuntimeAbi | նույն ֆունկցիաները, անփոփոխ քանակ | `runtimeabi_test.cxx` |
| C ABI probe | C-ից դաշտերի offset-ներ | `runtime_abi_probe.c` |
| Verify | module-ը վավեր է | `runtimeabi_test.cxx` |

### 8.3. Ընդունման ստուգում

```sh
ctest --test-dir build -R prunus.tests --output-on-failure
```

## 9. Ընթացիկ վիճակը և բացերը

Իրականացված է.

- `%avium.text`-ի named struct-ը՝ `{ptr, size_t, i8}`,
- `size_t`-ի լայնությունը՝ DataLayout-ից,
- լեզվի lowering-ի համար անհրաժեշտ 19 runtime ֆունկցիաների հայտարարությունները,
- `strBool`-ի `ZExt` attribute-ը,
- C/LLVM ABI layout-ի թեստը,
- բոլոր պարտադիր entry point-ների թեստը,
- կրկնակի `RuntimeAbi`-ի idempotence-ի թեստը։

Բացեր.

1. `avium_print_real`/`avium_print_bool`-ը դիտավորյալ բացակայում են։
   Եթե ապագայում `Print`-ը ստանա overload, աղյուսակը պետք է
   ընդլայնվի և՛ այստեղ, և՛ runtime-ում, և՛ ABI թեստում։
2. `avium_element_type`-ի `i32` ենթադրությունը հիմնված է ընթացիկ C
   ABI-ի վրա. այլ target-ի դեպքում պետք է վերանայվի։
3. ABI-ի versioning չկա. runtime-ի և codegen-ի անհամատեղելի
   տարբերակները կբացահայտվեն միայն link/վարքով։

## 10. Հղումներ

- [`08-runtime-spec.md`](08-runtime-spec.md) — runtime-ի վարքը
- [`runtime/design.md`](../runtime/design.md) — ABI-ի նախագծային
  բացատրությունը
- [`10-ircodegen-spec.md`](10-ircodegen-spec.md) — RuntimeAbi-ի սպառողը
- [`runtime/include/`](../runtime/include/) — C հայտարարությունները
