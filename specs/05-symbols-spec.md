# SymbolTable մոդուլի սպեցիֆիկացիա

**Կարգավիճակ՝** ամբողջական
**Իրականացման կարգ՝** 05
**Սկզբնաղբյուր՝** `src/symbols.hxx`, `src/symbols.cxx`
**Թեստեր՝** `tests/symbols_test.cxx`, անուղղակի՝ `tests/semantic_test.cxx`
**Նորմատիվ հիմք՝** [`00-language.md`](00-language.md) «Անունների եզակիությունը»

## 1. Նպատակը և սահմանը

`SymbolTable`-ը պահում է ծրագրում հանդիպող ենթածրագրերի և փոփոխականների
նկարագրիչները՝ կայուն `SymbolId`-ներով, և իրականացնում է անունների
տեսանելիության տիրույթների (scopes) որոնումը։

Մոդուլը **չի** անում հետևյալը.

- չի ստուգում տիպերը,
- չի հայտնաբերում անհայտ անուններ (դա semantic-ի ախտորոշումն է),
- չի կապում `NodeId`-ները սիմվոլներին (դա `SemanticModel`-ի գործն է),
- չի որոշում մուտքի կետը,
- չի պահում արտահայտությունների տիպեր,
- չի կառավարում AST-ի կյանքը. պահում է միայն ցուցիչներ դրա տիպերին։

## 2. Կախվածություններ և տվյալների հոսք

```text
AST Type* ──► VariableSymbol / SubroutineSignature
                         │
                         ▼
                   SymbolTable
                         │
        SemanticModel (NodeId → SymbolId)
                         │
                         ▼
                     IRCodeGen
```

`SymbolTable`-ը կախված է `ast.hxx`-ից՝ `Type`-ի և `ScalarType`-ի համար։
Այն չի կախված `semantic.hxx`-ից, `parser.hxx`-ից կամ LLVM-ից։

## 3. Հիմնական տիպերը

```cpp
using SymbolId = std::uint32_t;
inline constexpr SymbolId UnknownSymbol = 0;

enum class VariableStorage {
    Local,
    Parameter,
    ForVariable,
};

struct SubroutineSignature {
    std::vector<const Type*> parameters;
    const ScalarType* returnType{};
};

struct Symbol {
    SymbolId id{UnknownSymbol};
    std::string name;
};

struct VariableSymbol final : Symbol {
    const Type* type;
    VariableStorage storage{VariableStorage::Local};
};

struct SubroutineSymbol final : Symbol {
    SubroutineSignature signature;
    bool builtin{false};
};

using SymbolValue = std::variant<VariableSymbol, SubroutineSymbol>;
```

Պահանջներ.

1. `SymbolId`-ն **ՊԱՐՏԱՎՈՐ Է** լինի եզակի և դրական. `0`-ն վերապահված է
   `UnknownSymbol`-ի համար։
2. `Symbol::id`-ն **ՊԱՐՏԱՎՈՐ Է** լրացվի միայն աղյուսակում գրանցելիս։
3. `VariableSymbol::type`-ը պարտավոր է ցույց տալ AST-ի կամ ստատիկ
   `scalarType()`-ի կենդանի `Type`-ին։ `nullptr` չի թույլատրվում։
4. `SubroutineSignature::parameters`-ը պահում է պարամետրերի տիպերը՝
   աղբյուրի հերթականությամբ։ Բաց զանգվածի տիպը `ArrayType` է՝
   `_size == nullptr`։
5. `SubroutineSignature::returnType == nullptr`-ը նշանակում է պրոցեդուրա։
6. `SubroutineSymbol::builtin`-ը ճշմարիտ է միայն ներդրված
   ենթածրագրերի համար. օգտագործողի ենթածրագիրը չի կարող դնել այն։

## 4. Հանրային ինտերֆեյս

```cpp
class SymbolTable {
public:
    SymbolTable();
    ~SymbolTable();

    SymbolTable(SymbolTable&&) noexcept;
    SymbolTable& operator=(SymbolTable&&) noexcept;
    SymbolTable(const SymbolTable&) = delete;
    SymbolTable& operator=(const SymbolTable&) = delete;

    void openScope();
    bool closeScope();

    SymbolId declareVariable(VariableSymbol symbol);
    SymbolId declareSubroutine(SubroutineSymbol symbol);

    std::optional<SymbolId> lookup(std::string_view name) const;
    std::optional<SymbolId> lookupSubroutine(std::string_view name) const;
    bool declaredInCurrentScope(std::string_view name) const;

    const Symbol& symbol(SymbolId id) const;
    const VariableSymbol* variable(SymbolId id) const;
    const SubroutineSymbol* subroutine(SymbolId id) const;
    std::size_t size() const noexcept;
};
```

### 4.1. Տիրույթների կառուցվածքը

- Կոնստրուկտորը **ՊԱՐՏԱՎՈՐ Է** բացի գլոբալ տիրույթը. աղյուսակը միշտ
  ունի առնվազն մեկ տիրույթ։
- `openScope()`-ը ավելացնում է նոր ներքին տիրույթ։
- `closeScope()`-ը փակում է վերջին տիրույթը և վերադարձնում `true`։
  Գլոբալ տիրույթը փակել չի կարելի. այդ դեպքում վերադարձնում է `false`
  և չի փոխում վիճակը։
- Գլոբալ տիրույթը `_scopes.front()`-ն է. ենթածրագրերը միշտ գրանցվում
  են այնտեղ, անկախ ընթացիկ տիրույթից։
- Փոփոխականները գրանցվում են ընթացիկ (`_scopes.back()`) տիրույթում։

### 4.2. Հայտարարում

`declareVariable` և `declareSubroutine` վերադարձնում են.

- նոր `SymbolId`, եթե անունը բացակայում է նշված տիրույթում,
- `UnknownSymbol`, եթե նույն տիրույթում արդեն կա այդ անունով սիմվոլ։

Պահանջներ.

1. Կրկնությունը որոշվում է **միայն նույն տիրույթում**։ Ներքին տիրույթում
   նույն անունը կարող է ստվերել արտաքինը։
2. `declareVariable`-ը **ՉՊԵՏՔ Է** համարի գլոբալ ենթածրագրի անունը
   կրկնություն, եթե այն գտնվում է այլ տիրույթում։ Այսպիսով պարամետրը կամ
   լոկալը կարող է ունենալ նույն անունը, ինչ ենթածրագիրը։
3. `declareSubroutine`-ը **ՊԱՐՏԱՎՈՐ Է** գրանցի միայն գլոբալ տիրույթում։
   Ներկա API-ն թույլ է տալիս կանչել ցանկացած պահի, բայց semantic-ը այն
   կանչում է միայն գլոբալ փուլում։
4. Հաջող հայտարարումից հետո `symbol(id).name`-ը հավասար է մուտքային
   անվանը, իսկ `id`-ն՝ վերադարձված ID-ին։
5. Անունները **ՊԱՐՏԱՎՈՐ Է** լինեն զգայուն ռեգիստրի նկատմամբ. `Foo`-ն և
   `foo`-ն տարբեր անուններ են։

### 4.3. Որոնում

- `lookup(name)`-ը որոնում է ներքինից արտաքին և վերադարձնում առաջին
  համապատասխան սիմվոլի ID-ն՝ անկախ սիմվոլի տեսակից։
- `lookupSubroutine(name)`-ը որոնում է ներքինից արտաքին, բայց
  **բաց է թողնում** փոփոխական սիմվոլները և վերադարձնում է միայն
  `SubroutineSymbol`-ը։ Սա թույլ է տալիս, որ լոկալ փոփոխականը չկանգնեցնի
  համանուն ենթածրագրի կանչը։
- `declaredInCurrentScope(name)`-ը ստուգում է միայն ընթացիկ տիրույթը։
- Չգտնված անունը վերադարձնում է `std::nullopt`։

### 4.4. Սիմվոլի հասանելիություն

- `symbol(id)`-ը վերադարձնում է ընդհանուր `Symbol`-ը։
- `variable(id)`-ը վերադարձնում է `VariableSymbol*` կամ `nullptr`, եթե
  ID-ն վերաբերում է ենթածրագրի։
- `subroutine(id)`-ը վերադարձնում է `SubroutineSymbol*` կամ `nullptr`,
  եթե ID-ն վերաբերում է փոփոխականի։
- `size()`-ը վերադարձնում է գրանցված սիմվոլների քանակը։

## 5. Նախապայմաններ և սխալներ

1. `symbol`, `variable`, `subroutine` և `symbolValue`-ի համար `id`-ն
   **ՊԱՐՏԱՎՈՐ Է** լինի վավեր՝ `1 <= id < nextId`։
2. Անվավեր ID-ն (`0` կամ `>= nextId`) **ՊԱՐՏԱՎՈՐ Է** առաջացնի
   `std::out_of_range`։ Սա ծրագրավորողի սխալ է, ոչ լեզվական
   ախտորոշում։
3. Վավեր ID-ի դեպքում սխալ տեսակի հարցումը (`variable` ենթածրագրի
   ID-ով) վերադարձնում է `nullptr`, ոչ բացառություն։
4. `closeScope()`-ը գլոբալ տիրույթում վերադարձնում է `false` և չի
   նետում բացառություն։
5. `declareVariable`/`declareSubroutine`-ը չեն նետում բացառություն
   կրկնության դեպքում. վերադարձնում են `UnknownSymbol`։

## 6. Ինվարիանտներ

- `_scopes.size() >= 1` ցանկացած ժամանակ։
- `_nextId`-ը միապաղաղ աճում է. ID-ները չեն վերօգտագործվում։
- `_symbols.size() == _nextId - 1`։
- `_symbols[id - 1]`-ը համապատասխանում է `id`-ին։
- Գլոբալ տիրույթում կարող են լինել միայն ենթածրագրեր (և ներդրված
  ենթածրագրեր), քանի որ լեզուն գլոբալ փոփոխականներ չի թույլատրում։
- Ներքին տիրույթներում կարող են լինել միայն փոփոխականներ։
- Նույն տիրույթում նույն անունով երկու սիմվոլ չկա։
- Ներքին տիրույթի անունը կարող է ստվերել արտաքինին, բայց ոչ ջնջել այն։
- `SymbolTable`-ը move-only է. պատճենումը արգելված է, որպեսզի ID-ները
  և ցուցիչները չկրկնվեն։

## 7. Կյանքի տևողությունը

1. `SymbolTable`-ը **ՉՊԵՏՔ Է** ապրի ավելի երկար, քան այն `Type`
   օբյեկտները, որոնց ցուցիչները պահում է։ Գործնականում `Program`-ը
   պետք է ապրի աղյուսակից ավելի երկար։
2. `SubroutineSignature::parameters`-ի և `VariableSymbol::type`-ի
   ցուցիչները **ՉՊԵՏՔ Է** փոխարինվեն AST-ի վերակառուցմամբ. AST-ը
   անփոփոխ է parse-ից հետո։
3. `SymbolTable`-ի move-ը տեղափոխում է բոլոր տիրույթներն ու սիմվոլները՝
   պահպանելով ID-ները։

## 8. Ճշտության չափանիշներ

### 8.1. Ֆունկցիոնալ

1. Հայտարարումը և որոնումը աշխատում են ըստ տիրույթների կանոնների։
2. Կրկնությունը նույն տիրույթում վերադարձնում է `UnknownSymbol`։
3. Ներքին տիրույթի ստվերումը ճիշտ է. `lookup`-ը վերադարձնում է
   ներքինը, `lookupSubroutine`-ը՝ արտաքին ենթածրագիրը։
4. `closeScope`-ը չի փակում գլոբալը։
5. ID-ները եզակի են և կայուն։
6. Անվավեր ID-ն նետում է `std::out_of_range`, սխալ տեսակը՝
   `nullptr`։
7. `size()`-ը համապատասխանում է գրանցված սիմվոլների քանակին։

### 8.2. Թեստերի մատրից

| Դեպք | Ինչ է ստուգվում | Թեստ |
|---|---|---|
| Հայտարարում/որոնում | փոփոխականի ID և տիպ | `symbols_test.cxx` |
| Կրկնություն | նույն տիրույթում `UnknownSymbol` | `symbols_test.cxx` |
| Ստվերում | ներքինը գտնվում է առաջինը | `symbols_test.cxx` |
| Ենթածրագիր/փոփոխական | `lookupSubroutine`-ը բաց է թողնում փոփոխականը | `symbols_test.cxx` |
| Պրոցեդուրա | `returnType == nullptr` | `symbols_test.cxx` |
| Գլոբալ փակում | `closeScope() == false` | `symbols_test.cxx` |
| Անվավեր ID | `std::out_of_range` | `symbols_test.cxx` |
| Սխալ տեսակ | `nullptr` | `symbols_test.cxx` |
| Move | ID-ները պահպանվում են | `symbols_test.cxx` |
| Builtin դրոշ | ներդրված ենթածրագիր | անուղղակի՝ semantic |

### 8.3. Ընդունման ստուգում

```sh
ctest --test-dir build -R prunus.tests --output-on-failure
```

## 9. Ընթացիկ վիճակը և բացերը

Իրականացված է.

- տիրույթների stack-ը,
- փոփոխականների և ենթածրագրերի հայտարարումը,
- ներքին→արտաքին որոնումը,
- ենթածրագրերի որոնումը՝ փոփոխականների բացթողմամբ,
- ID-ների միապաղաղ հաշվիչը,
- move-only կիսահատկությունը,
- հիմնական unit թեստերը։

Բացեր.

1. `declareSubroutine`-ը տեխնիկապես կարելի է կանչել ներքին տիրույթում,
   բայց այն միշտ գրում է գլոբալ։ API-ն կարող է ավելի խիստ լինել
   (առանձին `declareGlobalSubroutine`), բայց ներկա պայմանագիրը բավարար
   է semantic-ի համար։
2. `lookup`-ը յուրաքանչյուր տիրույթում ստեղծում է `std::string`՝
   `std::string_view`-ից։ Սա արտադրողականության, ոչ ճշտության հարց է։
3. Գլոբալ տիրույթում փոփոխական հայտարարելու արգելքը API-ով
   պարտադրված չէ. դա semantic-ի պարտականությունն է։ Կարելի է ապագայում
   ավելացնել պատահական օգտագործման դեմ պաշտպանություն։
4. Սիմվոլների անունների բառարանում զուգահեռ մուտք չկա. մոդուլը
   միահոսք է։

## 10. Հղումներ

- [`00-language.md`](00-language.md), «Անունների եզակիությունը»
- [`06-semantic-spec.md`](06-semantic-spec.md), հայտարարման և լուծման կանոնները
- [`01-ast-spec.md`](01-ast-spec.md), `Type`-ի սեփականությունը
- [`10-ircodegen-spec.md`](10-ircodegen-spec.md), `SymbolId`-ով storage-ը
