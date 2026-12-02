# LLVM IR CodeGen մոդուլի սպեցիֆիկացիա

**Կարգավիճակ՝** մասնակի (կմախք)
**Իրականացման կարգ՝** 10
**Սկզբնաղբյուր՝** `src/ircodegen.hxx`, `src/ircodegen.cxx`
**Թեստեր՝** `tests/ircodegen_test.cxx`
**Նորմատիվ հիմք՝** [`ir-codegen-plan.md`](../ir-codegen-plan.md),
[`06-semantic-spec.md`](06-semantic-spec.md), [`09-runtimeabi-spec.md`](09-runtimeabi-spec.md),
[`08-runtime-spec.md`](08-runtime-spec.md)

## 1. Նպատակը և սահմանը

`IRCodeGen`-ը սեմանտիկորեն վավեր `Program`-ից կառուցում է LLVM IR՝
օգտագործելով նույն `SymbolTable`-ը և `SemanticModel`-ը, որոնցով ծրագիրը
վերլուծվել է։ Այն **ՉՊԵՏՔ Է** կրկնի անունների լուծումը կամ տիպերի
ստուգումը. դրանք արդեն արված են, և codegen-ը հենվում է դրանց վրա։

Մոդուլը **չի** անում հետևյալը.

- չի կարդում աղբյուր կամ վերլուծում քերականությունը,
- չի ստուգում լեզվական տիպերը,
- չի ստեղծում object file,
- չի link անում runtime-ը,
- չի գործարկում ծրագիրը,
- չի իրականացնում CLI-ն,
- չի ղեկավարում runtime-ի հիշողությունը ձեռքով. դա անում է
  `avium-runtime`-ը։

## 2. Մուտքը և նախապայմանները

```cpp
IRCodeGen(llvm::LLVMContext& context, Program& program,
    const SymbolTable& symbols, const SemanticModel& model);

std::expected<std::unique_ptr<llvm::Module>, Error> generate();
```

Նախապայմաններ.

1. `program`-ը **ՊԱՐՏԱՎՈՐ Է** անցած լինի հաջող semantic analysis-ով։
2. `symbols`-ը և `model`-ը **ՊԱՐՏԱՎՈՐ Է** լինեն հենց այն օբյեկտները,
   որոնցով վերլուծվել է `program`-ը։
3. `model.entryPoint()`-ը **ՊԱՐՏԱՎՈՐ Է** դրված լինի և ցույց տա վավեր
   `Main` պրոցեդուրային։
4. Բոլոր `Subroutine`/`Variable`/`Call`/`Apply` հանգույցները
   **ՊԱՐՏԱՎՈՐ Է** ունենան `SemanticModel`-ի կապեր։
5. Բոլոր արտահայտությունները **ՊԱՐՏԱՎՈՐ Է** ունենան պահված տիպ։
6. `context`-ը **ՊԱՐՏԱՎՈՐ Է** ապրի module-ից ավելի երկար։
7. `IRCodeGen`-ը **ՉՊԵՏՔ Է** կանչվի, եթե `Diagnostics::count() != 0`։

Այս նախապայմանների խախտումը **ներքին կոմպիլյատորի սխալ** է, ոչ
լեզվական ախտորոշում։ Codegen-ը պարտավոր է վերադարձնել `Error` կամ
անվտանգ ավարտվել, ոչ crash-ել։

## 3. Ելքը և սխալները

```cpp
std::expected<std::unique_ptr<llvm::Module>, Error> generate();
using Error = std::tuple<unsigned int, std::string>;
```

- Հաջողության դեպքում վերադարձվում է `llvm::verifyModule`-ով ստուգված
  `llvm::Module`։
- Ձախողման դեպքում վերադարձվում է `Error{line, message}`՝
  `std::unexpected`-ով։
- Codegen-ը **ՉՊԵՏՔ Է** օգտագործի `llvm::report_fatal_error()`,
  `abort()` կամ process-ի ավարտ։
- Codegen-ի սխալը **ՉՊԵՏՔ Է** համարվի նոր Կեռաս լեզվական
  ախտորոշում. այն ներքին pipeline-ի ձախողում է։
- Հաջող `generate()`-ից հետո `_builder`-ի insertion point-ը
  **ՊԱՐՏԱՎՈՐ Է** մաքրվի. նույնը՝ ձախողման բոլոր ուղիներում։
- Մոդուլը **ՉՊԵՏՔ Է** վերադարձվի, եթե verifier-ը ձախողվել է։

## 4. Թիրախը և module-ի կարգավորումը

1. `generate()`-ը **ՊԱՐՏԱՎՈՐ Է** ստեղծի `llvm::Module`՝ `"prunus"`
   անունով։
2. **ՊԱՐՏԱՎՈՐ Է** initialize արվի native target-ը
   (`llvm::InitializeNativeTarget`)։
3. Module-ի target triple-ը **ՊԱՐՏԱՎՈՐ Է** լինի host-ի default
   triple-ը, իսկ CPU-ն՝ host CPU-ն։
4. Module-ի `DataLayout`-ը **ՊԱՐՏԱՎՈՐ Է** վերցվի ստեղծված
   `TargetMachine`-ից և դրվի **մինչև** `RuntimeAbi`-ի կառուցումը։
5. Այլ target-ներ **ՉԵՆ** աջակցվում ներկա փուլում. runtime-ը պետք է
   կոմպիլացված լինի նույն target-ի համար։
6. Target-ի բացակայությունը կամ `TargetMachine`-ի ձախողումը
   **ՊԱՐՏԱՎՈՐ Է** վերադարձվի `Error`-ով, ոչ crash-ով։

## 5. Module-ի կառուցվածքը

### 5.1. User subroutine-ները

1. Բոլոր user subroutine-ները **ՊԱՐՏԱՎՈՐ Է** նախապես հայտարարվեն
   մինչև որևէ մարմնի գեներացումը, որպեսզի forward, recursive և
   mutual կանչերը աշխատեն։
2. Անունը **ՊԱՐՏԱՎՈՐ Է** լինի `avium.subroutine.<SymbolId>`։
3. Linkage-ը **ՊԱՐՏԱՎՈՐ Է** լինի `InternalLinkage`։ Միայն C `main`-ն է
   external։
4. Ամեն ենթածրագիր **ՊԱՐՏԱՎՈՐ Է** ունենա ուղիղ մեկ `llvm::Function`։
5. Ենթածրագրի ստորագրությունը **ՊԱՐՏԱՎՈՐ Է** կառուցվի
   `SubroutineSymbol::signature`-ից, ոչ AST-ից նորից հաշվելով։

### 5.2. C `main` wrapper-ը

1. **ՊԱՐՏԱՎՈՐ Է** ստեղծվի `i32 @main()` external ֆունկցիա։
2. Այն **ՊԱՐՏԱՎՈՐ Է** կանչի entry-point subroutine-ը և
   վերադարձնի `i32 0`։
3. Entry point-ը **ՊԱՐՏԱՎՈՐ Է** վերցվի `SemanticModel::entryPoint()`-ից,
   ոչ անունով որոնումից։
4. Եթե entry function-ը չի գտնվել, **ՊԱՐՏԱՎՈՐ Է** վերադարձվի
   `Error`։
5. `main`-ը **ՉՊԵՏՔ Է** կրկնօրինակի `Main`-ի մարմինը. այն միայն
   wrapper է։

## 6. Ֆունկցիաների ABI-ն

### 6.1. Կեռասի ենթածրագրերի ABI-ն

| Կեռաս | LLVM պարամետր | LLVM վերադարձ | Նշում |
|---|---|---|---|
| `REAL` | `double` | `double` | արժեքով |
| `BOOL` | `i1` | `i1` | արժեքով |
| `TEXT` | `ptr` (`%avium.text*`) | `void` + առաջին `ptr` result | caller-ի storage |
| զանգված | `ptr` (`avium_array*`) | — | borrowed |
| պրոցեդուրա | — | `void` | — |
| `REAL`/`BOOL` ֆունկցիա | — | համապատասխան scalar | անմիջական |
| `TEXT` ֆունկցիա | առաջին `ptr` result | `void` | ոչ `sret` |

Պահանջներ.

1. `TEXT` վերադարձնող ֆունկցիան **ՊԱՐՏԱՎՈՐ Է** ունենա առաջին
   `ptr` պարամետր՝ caller-ի հատկացրած `avium_text*` storage-ը։
2. `TEXT` պարամետրը **ՊԱՐՏԱՎՈՐ Է** փոխանցվի storage-ի հասցեով, ոչ
   struct արժեքով։
3. Զանգվածը **ՊԱՐՏԱՎՈՐ Է** փոխանցվի որպես borrowed `avium_array*`։
4. Պրոցեդուրան **ՉՊԵՏՔ Է** վերադարձնի արժեք։
5. `BOOL`-ը **ՉՊԵՏՔ Է** փոխանցվի որպես `i8` user ABI-ում. այն `i1` է։
   `i8`-ը միայն C ABI-ի և զանգվածի storage-ի սահմանին է։
6. Բոլոր պարամետրերը **ՊԱՐՏԱՎՈՐ Է** փոխանցվեն ձախից աջ՝ ըստ
   ստորագրության։

### 6.2. Runtime ABI-ն

Codegen-ը **ՊԱՐՏԱՎՈՐ Է** օգտագործի `RuntimeAbi`-ի հայտարարությունները
և չստեղծի իր սեփական runtime declaration-ները։ `%avium.text`-ի
layout-ը, `size_t`-ը և բոլոր ստորագրությունները սահմանված են
[`09-runtimeabi-spec.md`](09-runtimeabi-spec.md)-ում։

## 7. Frame-ը, storage-ը և արժեքները

### 7.1. `FunctionFrame`

Ամեն ենթածրագրի համար **ՊԱՐՏԱՎՈՐ Է** պահվի.

- `llvm::Function* function`,
- `SymbolId subroutine`,
- `entry`, `body`, `cleanup` basic block-երը,
- `SymbolId -> Storage` քարտեզ,
- քանդվող լոկալների և temporary-ների ցանկ,
- scalar return slot,
- `TEXT` ֆունկցիայի result pointer,
- ընթացիկ վերադարձի տիպը։

### 7.2. `Storage`

```text
Storage
├── llvm::AllocaInst* slot
├── const Type* type
├── VariableStorage kind   // Local, Parameter, ForVariable
├── bool destroy           // cleanup-ում ոչնչացնե՞լ
└── bool borrowedArray     // parameter-ը չի ոչնչացվում
```

Պահանջներ.

1. Բոլոր `alloca`-ները **ՊԱՐՏԱՎՈՐ Է** լինեն entry block-ում, որպեսզի
   loop-ում stack-ը չաճի։
2. `REAL`/`BOOL` պարամետրը **ՊԱՐՏԱՎՈՐ Է** պահվի արժեքով՝ entry-ում։
3. `TEXT` պարամետրը **ՊԱՐՏԱՎՈՐ Է** պատճենվի entry-ում
   (`avium_text_copy`) և cleanup-ում ոչնչացվի (value semantics)։
4. Զանգված պարամետրը **ՊԱՐՏԱՎՈՐ Է** պահվի որպես borrowed
   descriptor pointer և cleanup-ում **ՉՊԵՏՔ Է** ոչնչացվի։
5. `FOR`-ի հաշվիչը **ՊԱՐՏԱՎՈՐ Է** ունենա storage և լինի տեսանելի
   ամբողջ ենթածրագրում՝ ըստ semantic-ի։
6. Բոլոր slot-երը **ՊԱՐՏԱՎՈՐ Է** ստանան անվտանգ default արժեք
   entry-ում՝ մինչև առաջին օգտագործումը։

### 7.3. Default արժեքները

| Տիպ | Default |
|---|---|
| `REAL` | `0.0` |
| `BOOL` | `false` (`i1 0`) |
| `TEXT` | դատարկ, borrowed `%avium.text` |
| զանգված | `null` descriptor |

Entry-ի default-ը անվտանգության ցանց է՝ մինչև առաջին `DIM`-ը կամ եթե
`DIM`-ը չկատարվի։ `DIM`-ի յուրաքանչյուր կատարում **ՊԱՐՏԱՎՈՐ Է** նորից
վերականգնի այդ արժեքը (տես 7.5)։

### 7.4. `RValue`

```text
RValue
├── llvm::Value* value
├── const Type* type
├── Kind { Scalar, Text, Array }
└── bool owned             // միայն TEXT-ի համար
```

Պահանջներ.

1. `Scalar`-ը վերադարձվում է LLVM արժեքով (`double`, `i1`)։
2. `TEXT`-ը վերադարձվում է `%avium.text*` storage-ի ցուցիչով։
   `owned`-ը որոշում է՝ արդյոք temporary-ն պետք է ոչնչացվի։
3. Զանգվածը վերադարձվում է `avium_array*` descriptor-ի ցուցիչով։
4. `owned == true` temporary-ն **ՊԱՐՏԱՎՈՐ Է** ոչնչացվի օգտագործումից
   անմիջապես հետո, ոչ միայն cleanup-ում, որպեսզի loop-ում
   temporary-ները չկուտակվեն։
5. Արտահայտությունների գնահատման կարգը **ՊԱՐՏԱՎՈՐ Է** լինի ձախից
   աջ. արգումենտներ, օպերանդներ, ինդեքս, արժեք։

### 7.5. `DIM`-ի կատարումը

`DIM`-ը դինամիկ կատարվող հրաման է։ Entry block-ում slot-երը ստանում են
անվտանգ default, բայց **ամեն `DIM`-ի կատարում** պարտավոր է վերականգնել
արժեքը.

| Տիպ | `DIM`-ի կատարման պահին |
|---|---|
| `REAL` | պահել `0.0` slot-ում |
| `BOOL` | պահել `false` slot-ում |
| `TEXT` | ոչնչացնել հին արժեքը և դնել դատարկ, borrowed `%avium.text` |
| զանգված | ոչնչացնել հին descriptor-ը և `avium_array_create`-ով ստեղծել նորը |

Պահանջներ.

1. Scalar `DIM`-ը **ՉՊԵՏՔ Է** լինի միայն entry-ի default. ամեն կատարման
   պահին այն **ՊԱՐՏԱՎՈՐ Է** նորից պահի default արժեքը։ Սա նշանակում է,
   որ loop-ի մեջ `DIM x AS REAL`-ը ամեն իտերացիա զրոյացնում է `x`-ը։
2. `TEXT` `DIM`-ը **ՊԱՐՏԱՎՈՐ Է** նախ ոչնչացնի հին արժեքը, ապա դնի
   դատարկ՝ borrowed տեքստ։ Կրկնվող `DIM`-ը loop-ում չպետք է leak առաջացնի։
3. Զանգվածի `DIM`-ը **ՊԱՐՏԱՎՈՐ Է** նախ `avium_array_destroy` անի հին
   descriptor-ի վրա (եթե `null` չէ), ապա հաշվարկի չափը մեկ անգամ և
   `avium_array_create` անի նոր descriptor։
4. Եթե `DIM`-ը չի կատարվում (օրինակ՝ կեղծ `IF`-ում կամ զրո իտերացիա
   ունեցող loop-ում), slot-ը **ՊԱՐՏԱՎՈՐ Է** պահպանի entry default-ը կամ
   ավելի վաղ կատարված `DIM`-ի արժեքը։
5. Local `TEXT`-ը և զանգվածը **ՊԱՐՏԱՎՈՐ Է** ոչնչացվեն cleanup-ում՝
   անկախ նրանից, թե քանի անգամ է `DIM` կատարվել։
6. `DIM`-ի չափի արտահայտությունը **ՊԱՐՏԱՎՈՐ Է** հաշվարկվի մեկ անգամ
   տվյալ կատարման համար. վավերությունը (դրական ամբողջ մաս, ներկայացելի)
   ստուգում է runtime-ը։

## 8. Lowering-ի պահանջները ըստ հանգույցի

Աղյուսակի «Կարգավիճակ» սյունը ցույց է տալիս ներկա իրականացումը։

| AST | Պահանջվող lowering | Կարգավիճակ |
|---|---|---|
| `Program` | հայտարարել ենթածրագրերը, գեներացնել մարմինները, ապա `main` | Մասնակի |
| `Subroutine` | frame, entry/body/cleanup, պարամետրեր, return slot | Մասնակի (միայն entry) |
| `Sequence` | հաջորդական emit; terminator-ից հետո հրաման չավելացնել | Մասնակի |
| `Dim` | ամեն կատարման պահին scalar/text reset, array destroy+create | Նախատեսված |
| `Let` | scalar store; text copy/move-assign; array element accessor | Նախատեսված |
| `If`/`IfBranch` | condition/then/next/merge block-եր | Նախատեսված |
| `While` | condition/body/exit block-եր | Նախատեսված |
| `For` | begin/end/step մեկ անգամ, counter slot, `<=`/`>=` | Նախատեսված |
| `Call` | procedure call՝ առանց արդյունքի | Նախատեսված |
| `Return` | scalar return slot կամ text result, ապա cleanup | Նախատեսված |
| `Boolean` | `i1` constant | Նախատեսված |
| `Number` | `double` constant | Նախատեսված |
| `Text` | global `[N x i8]` + borrowed `%avium.text` handle | Նախատեսված |
| `Variable` | scalar load կամ text/array storage pointer | Նախատեսված |
| `Unary` | `fneg`, `xor i1 true` կամ no-op | Նախատեսված |
| `Binary` | թվաբանություն, `fcmp`/`icmp`, text compare, index accessor | Նախատեսված |
| `Apply` | user function call կամ builtin runtime call | Նախատեսված |
| `Index` | `avium_*_array_at`; `TEXT`-ի դեպքում՝ borrowed pointer | Նախատեսված |

## 9. Կառավարման հոսքը

### 9.1. Ընդհանուր կանոններ

1. Ամեն basic block **ՊԱՐՏԱՎՈՐ Է** ավարտվի ճիշտ terminator-ով
   (`br`, `ret`, `switch` և այլն)։
2. Terminator ունեցող block-ում **ՉՊԵՏՔ Է** ավելացվի հրահանգ։
   Ստուգումը՝ `block->empty() || !block->back().isTerminator()`։
3. Անհասանելի հրահանգները **ՊԱՐՏԱՎՈՐ Է** բաց թողնվեն, ոչ
   գեներացվեն մեռած block-ում։
4. Ամեն `IF`/`WHILE`/`FOR` **ՊԱՐՏԱՎՈՐ Է** ունենա merge/exit block,
   որտեղ շարունակվում է հաջորդ հրամանը։
5. Nested control flow-ը **ՉՊԵՏՔ Է** խառնի block-երի insertion point-ը։
6. `RETURN`-ը **ՊԱՐՏԱՎՈՐ Է** branch անի ընդհանուր cleanup block, ոչ
   ուղիղ `ret` (բացառությամբ cleanup-ի ներսի վերջնական `ret`-ի)։

### 9.2. `IF`/`ELSEIF`/`ELSE`

1. Ամեն ճյուղի պայմանը **ՊԱՐՏԱՎՈՐ Է** գեներացվի հաջորդական
   block-ում և ավարտվի `br i1`-ով դեպի ճյուղի մարմին կամ հաջորդ
   պայման։
2. `ELSE`-ի բացակայության դեպքում կեղծ ճյուղը **ՊԱՐՏԱՎՈՐ Է** գնա
   merge block։
3. Բոլոր ճյուղերի մարմինները **ՊԱՐՏԱՎՈՐ Է** ավարտվեն `br` դեպի
   merge, եթե արդեն terminator չունեն։
4. Merge block-ից հետո շարունակվում է հաջորդ հրամանը։

### 9.3. `WHILE`

1. **ՊԱՐՏԱՎՈՐ Է** ստեղծվի condition, body և exit block։
2. Condition-ը **ՊԱՐՏԱՎՈՐ Է** վերահաշվարկվի ամեն իտերացիայում։
3. Body-ն **ՊԱՐՏԱՎՈՐ Է** ավարտվի `br` դեպի condition, եթե
   terminator չունի։
4. `false` պայմանը **ՊԱՐՏԱՎՈՐ Է** գնա exit՝ առանց body-ն կատարելու։

### 9.4. `FOR`

1. `begin`, `end`, `step` արտահայտությունները **ՊԱՐՏԱՎՈՐ Է**
   հաշվարկվեն ուղիղ մեկ անգամ՝ ցիկլից առաջ։
2. Հաշվիչը **ՊԱՐՏԱՎՈՐ Է** պահվի storage-ում և ստանա `begin` արժեքը։
3. Դրական քայլի դեպքում պայմանը `counter <= end` է, բացասականի
   դեպքում՝ `counter >= end`։
4. Քայլի նշանը **ՊԱՐՏԱՎՈՐ Է** որոշվի `step`-ի արժեքից (կամ
   հաստատունից), ոչ ենթադրությամբ։
5. Body-ից հետո հաշվիչը **ՊԱՐՏԱՎՈՐ Է** ավելացվի `step`-ով։
6. Եթե body-ն փոխում է հաշվիչը, պայմանը **ՊԱՐՏԱՎՈՐ Է** օգտագործի
   ընթացիկ արժեքը, ոչ պահված սկզբնականը։
7. `step == 0`-ն semantic-ը մերժում է միայն հաստատունի դեպքում.
   codegen-ը պարտավոր չէ լրացուցիչ ստուգել, բայց չպետք է անվերջ
   ցիկլ ստեղծի միտումնավոր։

## 10. Արտահայտությունների lowering-ը

### 10.1. Հաստատուններ և փոփոխականներ

- `Boolean` → `i1` constant (`true`/`false`)։
- `Number` → `double` constant։
- `Text` → private global `[N x i8]`՝ NUL-ավարտված, և `%avium.text`
  constant handle՝ `owned == false`։ Դատարկ տեքստի համար
  **ՊԱՐՏԱՎՈՐ Է** լինի մեկ ընդհանուր handle։
- `Variable` → scalar-ի դեպքում load storage-ից. `TEXT`/զանգվածի
  դեպքում՝ storage-ի ցուցիչը (borrowed)։

### 10.2. Ունար գործողություններ

| Գործողություն | LLVM |
|---|---|
| ունար `+` | no-op |
| ունար `-` | `fneg double` |
| `NOT` | `xor i1 %x, true` |

### 10.3. Բինար թվաբանություն

| Գործողություն | LLVM | Նշում |
|---|---|---|
| `+` | `fadd double` | — |
| `-` | `fsub double` | — |
| `*` | `fmul double` | — |
| `/` | `fdiv double` | IEEE բաժանում |
| `\` | `fdiv` + `llvm.trunc` | քանորդը՝ դեպի զրո կլորացված |
| `MOD` | `frem double` | մնացորդը՝ ըստ dividend-ի նշանի |
| `^` | `llvm.pow.f64` | կամ համարժեք `pow` declaration |

Պահանջներ.

1. `\`-ի արդյունքը **ՊԱՐՏԱՎՈՐ Է** լինի 0 կոտորակային մասով `REAL`։
2. `MOD`-ի արդյունքը **ՊԱՐՏԱՎՈՐ Է** լինի 0 կոտորակային մասով `REAL`։
3. `NaN`, `±inf`, `-0.0` վարքը **ՊԱՐՏԱՎՈՐ Է** մնա IEEE 754-ի։
4. `^`-ը **ՊԱՐՏԱՎՈՐ Է** լինի աջ զուգորդական՝ համաձայն Parser-ի
   ծառի. codegen-ը չի վերաձևավորում ծառը։

### 10.4. Համեմատություններ և տրամաբանություն

| Գործողություն | LLVM |
|---|---|
| `=` (`REAL`) | `fcmp oeq` |
| `<>` (`REAL`) | `fcmp une` |
| `<`, `<=`, `>`, `>=` (`REAL`) | `fcmp olt/ole/ogt/oge` |
| `=`, `<>` (`BOOL`) | `icmp eq/ne` |
| `=`/`<>`/`<`/... (`TEXT`) | `avium_text_compare` + `icmp` |
| `AND` | short-circuit branch + PHI |
| `OR` | short-circuit branch + PHI |

Պահանջներ.

1. `AND`-ը **ՊԱՐՏԱՎՈՐ Է** չհաշվարկի աջ օպերանդը, եթե ձախը
   `false` է։
2. `OR`-ը **ՊԱՐՏԱՎՈՐ Է** չհաշվարկի աջ օպերանդը, եթե ձախը `true` է։
3. Short-circuit-ը **ՊԱՐՏԱՎՈՐ Է** իրականացվի branch + PHI-ով, ոչ
   `select`-ով, որպեսզի աջ կողմի side effect-ները չկատարվեն։
4. `TEXT` համեմատությունը **ՊԱՐՏԱՎՈՐ Է** լինի բովանդակությամբ, ոչ
   pointer-ով։
5. `fcmp`-ի `NaN` վարքը **ՊԱՐՏԱՎՈՐ Է** համապատասխանի լեզվի
   IEEE-ին. `=`-ը `false` է `NaN`-ի համար, `<>`-ը՝ `true`։

### 10.5. `&` և `[]`

- `&` → `avium_text_concat(result, left, right, line)`՝ նոր owned
  temporary։
- `[]` → զանգվածի տիպին համապատասխան `avium_text_array_at`,
  `avium_real_array_at` կամ `avium_bool_array_at`։
- `TEXT` տարրի ընթերցումը **ՊԱՐՏԱՎՈՐ Է** վերադարձնի borrowed
  pointer՝ առանց ownership փոխանցելու։
- `BOOL` տարրի load/store-ը **ՊԱՐՏԱՎՈՐ Է** օգտագործի `i8`
  storage՝ `i1`-ի հետ փոխարկումով (`trunc`/`zext`)։

## 11. `TEXT`-ի ownership-ը և cleanup-ը

1. `TEXT` literal-ը **ՊԱՐՏԱՎՈՐ Է** լինի borrowed (`owned == false`)։
2. `Input`, `STR`, `concatenation` և `TEXT` վերադարձնող ֆունկցիան
   **ՊԱՐՏԱՎՈՐ Է** ստեղծեն owned արժեք։
3. Borrowed արժեքը գոյություն ունեցող storage-ին վերագրելիս
   **ՊԱՐՏԱՎՈՐ Է** օգտագործվի `avium_text_copy_assign`։
4. Դատարկ storage-ում պատճենելիս **ՊԱՐՏԱՎՈՐ Է**
   `avium_text_copy`։
5. Owned temporary-ն storage փոխանցելիս **ՊԱՐՏԱՎՈՐ Է**
   `avium_text_move_assign`։
6. Բոլոր owned local-ները և temporary-ները **ՊԱՐՏԱՎՈՐ Է**
   ոչնչացվեն ճիշտ մեկ անգամ։
7. `TEXT` parameter-ը **ՊԱՐՏԱՎՈՐ Է** պատճենվի entry-ում և
   cleanup-ում ոչնչացվի. callee-ն չի ոչնչացնում caller-ի արժեքը։
8. `TEXT` ֆունկցիայի result storage-ը **ՊԱՏԿԱՆՈՒՄ Է** caller-ին.
   callee-ն այն cleanup-ում **ՉՊԵՏՔ Է** ոչնչացնի, այլ միայն
   move/copy անի վերադարձի պահին։
9. Բոլոր `RETURN`-ները **ՊԱՐՏԱՎՈՐ Է** անցնեն ընդհանուր cleanup
   epilogue-ով, որտեղ ոչնչացվում են owned local-ները։
10. Cleanup-ը **ՉՊԵՏՔ Է** ոչնչացնի borrowed array parameter-ը կամ
    caller-ի text result storage-ը։

## 12. Զանգվածների lowering-ը

1. Local array slot-ը **ՊԱՐՏԱՎՈՐ Է** ստեղծվի entry-ում՝ `null`
   արժեքով։
2. `DIM`-ի պահին **ՊԱՐՏԱՎՈՐ Է** նախ ոչնչացվի հին descriptor-ը
   (`avium_array_destroy`), ապա կանչվի `avium_array_create`՝
   տարրի tag-ով, չափով և source line-ով։
3. Չափի արտահայտությունը **ՊԱՐՏԱՎՈՐ Է** հաշվարկվի մեկ անգամ։
4. Զանգվածի չափի, ինդեքսի և allocation-ի վավերությունը
   **ՊԱՐՏԱՎՈՐ Է** թողնվի runtime-ին։
5. `a[i]`-ի հասցեն **ՊԱՐՏԱՎՈՐ Է** ստացվի տիպին համապատասխան
   accessor-ով. անհամապատասխան accessor չի թույլատրվում։
6. `TEXT` զանգվածի տարրի վերագրումը **ՊԱՐՏԱՎՈՐ Է** օգտագործի
   copy-assign (borrowed) կամ move-assign (owned)։
7. `LEN(array)` → `avium_array_length`։
8. Cleanup-ում **ՊԱՐՏԱՎՈՐ Է** ոչնչացվեն միայն local array-ները,
   ոչ borrowed parameter-ները։
9. Կրկնվող `DIM`-ը loop-ում **ՊԱՐՏԱՎՈՐ Է** աշխատի առանց leak-ի. հին
   descriptor-ը ոչնչացվում է նորից առաջ։
10. Զանգվածի descriptor-ը **ՉՊԵՏՔ Է** պատճենվի որպես սեփականատեր։

## 13. Builtin-ների lowering-ը

| Builtin | LLVM/runtime | Նշում |
|---|---|---|
| `Print(TEXT)` | `avium_print(value, line)` | strict `TEXT` |
| `Input()` | `avium_input(result, line)` | caller-ի result storage |
| `NUM(TEXT)` | `avium_num(value, line)` | `REAL` |
| `STR(REAL)` | `avium_str(result, value, line)` | owned `TEXT` |
| `STR(BOOL)` | `avium_str_bool(result, value, line)` | owned `TEXT` |
| `LEN(TEXT)` | `avium_text_length(value)` | `REAL` |
| `LEN(array)` | `avium_array_length(array, line)` | `REAL` |

Պահանջներ.

1. Builtin-ը **ՊԱՐՏԱՎՈՐ Է** ընտրվի `SubroutineSymbol::builtin`-ով և
   կանոնական անունով, ոչ AST-ի անունով կրկնակի lookup-ով։
2. `STR`-ի `REAL`/`BOOL` տարբերակը **ՊԱՐՏԱՎՈՐ Է** ընտրվի
   արգումենտի տիպով։
3. `LEN`-ի `TEXT`/զանգված տարբերակը **ՊԱՐՏԱՎՈՐ Է** ընտրվի
   արգումենտի տիպով։
4. Source line-ը **ՊԱՐՏԱՎՈՐ Է** փոխանցվի այն runtime ֆունկցիաներին,
   որոնք ընդունում են `line`։
5. `Print`-ը **ՉՊԵՏՔ Է** կանչի `avium_print_real`/`avium_print_bool`,
   քանի դեռ լեզուն չի սահմանում overload։
6. `Input`-ի և `STR`-ի result storage-ը **ՊԱՐՏԱՎՈՐ Է** լինի
   գրելի և առանց նախնական ownership-ի։

## 14. User subroutine-ների կանչերը

1. `CALL`-ը **ՊԱՐՏԱՎՈՐ Է** գեներացվի որպես procedure call՝ առանց
   արդյունքի օգտագործման։
2. `REAL`/`BOOL` վերադարձնող `Apply`-ն **ՊԱՐՏԱՎՈՐ Է** օգտագործի
   call-ի անմիջական արդյունքը։
3. `TEXT` վերադարձնող `Apply`-ի համար caller-ը **ՊԱՐՏԱՎՈՐ Է**
   entry-ում հատկացնի դատարկ temporary storage և փոխանցի որպես
   առաջին result pointer։
4. `REAL`/`BOOL` արգումենտները **ՊԱՐՏԱՎՈՐ Է** փոխանցվեն արժեքով,
   `TEXT`-ը՝ storage-ի հասցեով, զանգվածը՝ borrowed descriptor-ով։
5. Callee-ն **ՊԱՐՏԱՎՈՐ Է** ընտրվի `SemanticModel`-ի `SymbolId`-ով,
   ոչ անունով։
6. Արգումենտների գնահատման կարգը **ՊԱՐՏԱՎՈՐ Է** լինի ձախից աջ։
7. `TEXT` արգումենտի owned temporary-ն **ՊԱՐՏԱՎՈՐ Է** ոչնչացվի
   կանչից հետո, երբ callee-ն արդեն պատճենել է այն։
8. Recursive, forward և mutual կանչերը **ՊԱՐՏԱՎՈՐ Է** աշխատեն
   նախնական հայտարարման շնորհիվ։

## 15. Սխալների վերաբերյալ պահանջներ

Codegen-ը **ՊԱՐՏԱՎՈՐ Է** վերադարձնի `Error` հետևյալ դեպքերում.

- չիրականացված lowering (ներկա փուլում),
- բացակայող `SemanticModel` կապ,
- անհայտ/անվավեր `SymbolId`,
- անհայտ runtime ֆունկցիա,
- անհամապատասխան տիպ, որը semantic-ը պետք է բացառեր,
- `verifyModule`-ի ձախողում,
- target-ի կամ `TargetMachine`-ի ձախողում,
- entry point-ի բացակայություն։

Պահանջներ.

1. `Error`-ի տողը **ՊԱՐՏԱՎՈՐ Է** լինի համապատասխան AST հանգույցի
   `line`-ը, երբ հնարավոր է։
2. Հաղորդագրությունը **ՊԵՏՔ Է** նկարագրի կոնկրետ ձախողումը, ոչ
   ընդհանուր «internal error»։
3. Codegen-ը **ՉՊԵՏՔ Է** տպի IR կամ մասնակի արդյունք մինչև
   հաջող ավարտը. դա անում է Driver-ը միայն հաջող վերադարձից հետո։
4. Ձախողումից հետո `_builder`-ի insertion point-ը **ՊԱՐՏԱՎՈՐ Է**
   մաքրվի, որպեսզի կրկնակի օգտագործումը չառաջացնի UB։

## 16. Դետերմինիզմ և արտադրողականություն

1. Նույն `Program`+`SymbolTable`+`SemanticModel`-ը **ՊԱՐՏԱՎՈՐ Է**
   տա նույն module-ի կառուցվածքը՝ նույն անուններով, block-երով և
   հրահանգների հերթականությամբ։
2. Text literal-ների cache-ը **ՊԱՐՏԱՎՈՐ Է** լինի դետերմինիստական.
   նույն բովանդակությունը պետք է տա նույն global-ը կամ
   համարժեք կայուն արդյունք։
3. Codegen-ը **ՉՊԵՏՔ Է** օգտագործի պատահականություն, ժամանակ կամ
   գործընթացի ID։
4. Ժամանակավոր արժեքների release-ը **ՊԱՐՏԱՎՈՐ Է** լինի այնքան
   վաղ, որքան անվտանգ է, հատկապես loop-երում։

## 17. Ճշտության չափանիշներ

### 17.1. Ֆունկցիոնալ

1. Բոլոր վավեր Կեռաս ծրագրերը, ներառյալ text/array/input-ը, ստանում
   են վավեր IR։
2. Codegen-ում **ՉԿԱ** «unsupported» ճյուղ վավեր AST հանգույցների
   համար (ներկա կմախքը բացառություն է, որը պետք է վերանա)։
3. Բոլոր `RETURN`-ները, loop-երը և nested block-երը անցնում են
   verifier-ով։
4. Text/array ownership-ը մաքուր է ASan/LSan-ով բոլոր ուղիներում։
5. `lli`-ով կամ native executable-ով ծրագրերը տալիս են ճիշտ
   stdout/stderr/exit։
6. Սխալ ներքին վիճակը վերադարձնում է `Error`, ոչ crash։

### 17.2. Թեստերի մատրից

| Մակարդակ | Ինչ է ստուգվում | Թեստ |
|---|---|---|
| Unit | function signature, block-եր, runtime call-եր | `ircodegen_test.cxx` |
| Structural | `verifyModule`, function/block count, PHI, branch | պետք է ընդլայնվի |
| Scalar | թվաբանություն, համեմատություն, `NOT`, short-circuit | պետք է ավելացվի |
| Control flow | `IF`/`WHILE`/`FOR`, nested, early return | պետք է ավելացվի |
| `DIM` semantics | loop-ում scalar reset, `TEXT` reset, array destroy+create, չկատարված `DIM` | պետք է ավելացվի |
| Calls | forward/recursive/mutual, բազմաթիվ արգումենտներ | պետք է ավելացվի |
| Text | literal, `&`, compare, copy/move, self-assignment | պետք է ավելացվի |
| Builtins | `Print`, `Input`, `NUM`, `STR`, `LEN` | պետք է ավելացվի |
| Arrays | բոլոր element type-երը, index, `DIM`, `LEN` | պետք է ավելացվի |
| Negative | unsupported node, missing binding, invalid IR | `ircodegen_test.cxx` + նոր |
| End-to-end | `.bas → .ll → .o → runtime link → executable` | պետք է ավելացվի |
| Sanitizer | text/array ownership բոլոր ուղիներով | պետք է ավելացվի |

Մեծ IR snapshot-ներ **ՉՊԵՏՔ Է** օգտագործվեն. նախընտրելի են
verifier-ը, կառուցվածքային ստուգումները և փոքր կայուն հատվածները։

### 17.3. Ընդունման ստուգում

```sh
ctest --test-dir build -R prunus.tests --output-on-failure
```

Ներկա փուլում ընդունման նվազագույնը.

- դատարկ `Main`-ը գեներացնում է վավեր module և C `main`,
- բոլոր ենթածրագրերը նախապես հայտարարված են,
- unsupported հանգույցը վերադարձնում է `Error`,
- module-ը անցնում է `verifyModule`-ով։

## 18. Ընթացիկ վիճակը և բացերը

Իրականացված է.

- module-ի ստեղծումը և target triple/DataLayout-ը,
- `RuntimeAbi`-ի կառուցումը,
- ենթածրագրերի նախնական հայտարարումը
  `avium.subroutine.<id>` անունով,
- function type-երի mapping-ը (`REAL`/`BOOL`/`TEXT`/զանգված),
- `TEXT` result-ի առաջին `ptr` պարամետրը,
- C `main` wrapper-ը,
- `verifyModule`-ը,
- statement/expression dispatch-ը,
- unsupported հանգույցի `Error` ուղին,
- դատարկ `Main`-ի և մի քանի ենթածրագրի թեստերը։

Դեռ **ՆԱԽԱՏԵՍՎԱԾ** են.

- `FunctionFrame`-ը, storage-ը և `RValue`-ն,
- entry/body/cleanup block-երի ամբողջական կառուցվածքը,
- scalar արտահայտությունները և `LET`-ը,
- `IF`/`WHILE`/`FOR`-ը,
- user call-երը և `TEXT` result ABI-ն,
- `TEXT` literal-ները, ownership-ը և builtin-ները,
- զանգվածները,
- verifier-ից բացի ownership-ի և cleanup-ի ամբողջական թեստերը։

Հայտնի ներքին պայմաններ.

1. `declareSubroutines`-ը և `emitMainWrapper`-ը ուղղակիորեն
   dereference են անում `SemanticModel`-ի կապերը. դա անվտանգ է միայն
   բաժին 2-ի նախապայմանների դեպքում։
2. Ներկա `emit(Subroutine&)`-ը ստեղծում է միայն `entry` block և
   մարմնից հետո ավելացնում `ret void`։ Cleanup/return slot դեռ չկա։
3. `emit(Sequence&)`-ը դեռ չի բաց թողնում terminator-ից հետո
   հրամանները. դա պարտադիր է դառնում control-flow-ի հետ։
4. Codegen-ի սխալի հաղորդագրությունները ներկա պահին անգլերեն են,
   մինչդեռ լեզվական ախտորոշումները՝ հայերեն։ Պետք է որոշել
   միասնական քաղաքականություն. առաջարկը՝ ներքին codegen-ի սխալները
   թողնել անգլերեն, իսկ օգտագործողին հասնողը՝ Driver-ում թարգմանել
   կամ ներառել համատեքստ։

## 19. Ինչ չի մտնում այս մոդուլի մեջ

- Object file-ի գեներացում (`llvm::TargetMachine::addPassesToEmitFile`)։
- Runtime-ի հետ link և executable-ի ստեղծում։
- CLI-ի `--emit-*` ռեժիմները։
- Optimization pipeline-ը։
- Debug info-ն։
- JIT-ը։
- Runtime-ի հիշողության կառավարման իրականացումը։

Այս ամենը պատկանում է Driver-ին կամ ապագա առանձին մոդուլների։

## 20. Բաց հարցեր

1. **`TEXT` temporary-ների ազատման կետը.** Արդյո՞ք բավարար է
   cleanup-ը, թե՞ պետք է ամեն temporary ազատվի օգտագործումից
   անմիջապես հետո։ Սպեցիֆիկացիան պահանջում է վերջինը՝ loop-երում
   leak-ից խուսափելու համար։
2. **`FOR`-ի քայլի նշանը.** Եթե `step`-ը դինամիկ արտահայտություն
   չէ (քերականությունը թույլ է տալիս միայն լիտերալ), կարելի է
   որոշել compile-time-ում։ Եթե ապագայում դինամիկ դառնա, պետք է
   runtime branch։
3. **`BOOL` զանգվածի storage-ը.** `i8` load/store + `trunc/zext`-ը
   պարտադիր է C ABI-ի համար, բայց պետք է ամրագրվի թեստով։
4. **Codegen-ի սխալների լեզուն և ձևը.** Հայերեն թե անգլերեն,
   `Error` թե `Diagnostics`։
5. **Optimization-ը.** Ներկա module-ը ստեղծվում է առանց optimization
   pipeline-ի. արդյո՞ք `generate()`-ը պետք է կիրառի սկզբնական
   canonicalization, թե՞ թողնի `.ll`-ը հում։
6. **Target-ի աջակցությունը.** Միայն host target, թե՞ նաև
   cross-compilation։ Ներկա պահանջը՝ host-only։

## 21. Հղումներ

- [`ir-codegen-plan.md`](../ir-codegen-plan.md) — փուլերի պլանը
- [`06-semantic-spec.md`](06-semantic-spec.md) — մուտքի նախապայմանները
- [`09-runtimeabi-spec.md`](09-runtimeabi-spec.md) — runtime հայտարարությունները
- [`08-runtime-spec.md`](08-runtime-spec.md) — runtime վարքը
- [`runtime/design.md`](../runtime/design.md) — ownership-ի պայմանագիրը
- [`book/ch07-llvm-ir.md`](../book/ch07-llvm-ir.md) — բացատրական գլուխը
