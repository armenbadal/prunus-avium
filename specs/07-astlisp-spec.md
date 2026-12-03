# AstLisp մոդուլի սպեցիֆիկացիա

**Կարգավիճակ՝** ամբողջական
**Իրականացման կարգ՝** 07
**Սկզբնաղբյուր՝** `src/astlisp.hxx`, `src/astlisp.cxx`
**Թեստեր՝** `tests/astlisp_test.cxx`
**Նորմատիվ հիմք՝** [`01-ast-spec.md`](01-ast-spec.md)

## 1. Նպատակը և սահմանը

`AstLisp`-ը AST-ը վերածում է կայուն, մեքենայաընթեռնելի S-expression
ներկայացման՝ վրիպազերծման, `--emit-ast`-ի, թեստերի և գրքի օրինակների
համար։

Մոդուլը **չի** անում հետևյալը.

- չի վերականգնում Կեռասի աղբյուրը,
- չի պարունակում տողի համար, `NodeId` կամ իմաստային կապեր,
- չի ստուգում քերականությունը կամ տիպերը,
- չի ձևափոխում AST-ը,
- չի հանդիսանում պաշտոնական interchange ֆորմատ (սխեմա չկա)։

## 2. Հանրային ինտերֆեյս

```cpp
class AstLisp {
public:
    void emit(Program& node, std::ostream& output);

    std::string format(Node& node);
    std::string format(Program& node);
    std::string format(Subroutine& node);
    std::string format(Sequence& node);
    std::string format(Dim& node);
    std::string format(Let& node);
    std::string format(If& node);
    std::string format(IfBranch& node);
    std::string format(While& node);
    std::string format(For& node);
    std::string format(Call& node);
    std::string format(Return& node);

    std::string format(ScalarType& node);
    std::string format(ArrayType& node);
    std::string format(Apply& node);
    std::string format(Binary& node);
    std::string format(Unary& node);
    std::string format(Variable& node);
    std::string format(Text& node);
    std::string format(Number& node);
    std::string format(Boolean& node);
};
```

- `format(...)`-ը վերադարձնում է մեկ S-expression՝ առանց վերջնական նոր
  տողի։
- `emit(...)`-ը գրում է `format(program)`-ը և մեկ `\n`։
- Մուտքային AST-ը **ՉՊԵՏՔ Է** փոփոխվի. API-ն ընդունում է ոչ-const
  հղումներ պատմական պատճառով, բայց վարքը read-only է։

## 3. Ներկայացման ձևաչափը

Ընդհանուր տեսքը.

```text
(avium-<node-kind> :field value :field value ...)
```

- Բոլոր հանգույցների պիտակները սկսվում են `avium-` նախածանցով։
- Դաշտերի հերթականությունը **ՊԱՐՏԱՎՈՐ Է** լինի կայուն և համապատասխանի
  ստորև աղյուսակին։
- Դատարկ ցանկերը ներկայացվում են որպես դատարկ տեղամաս (`:items`-ից
  հետո ոչինչ), ոչ `NIL`։
- Բացակայող կամընտրական դաշտը ներկայացվում է որպես `NIL` կամ
  բացակայում է այնտեղ, որտեղ աղյուսակը դա է սահմանում։

### 3.1. Հանգույցների ամբողջական աղյուսակը

| Հանգույց | Ձևաչափ | Օրինակ |
|---|---|---|
| `Program` | `(avium-program :subroutines <sub>...)` | `(avium-program :subroutines (avium-subroutine ...))` |
| `Subroutine` | `(avium-subroutine :name "N" :parameters '(<p>...) :return-type <t> :body <seq>)` | `:return-type NIL` պրոցեդուրայի համար |
| `Sequence` | `(avium-sequence :items <stmt>...)` | դատարկ՝ `(avium-sequence :items)` |
| `Dim` | `(avium-dim :name "N" :type <t>)` | — |
| `Let` | `(avium-let (avium-variable :name "N")[:index <e>] :value <e>)` | — |
| `If` | `(avium-if :branches <branch>... :alternative <seq>)` | `:alternative`-ը միշտ կա. `ELSE`-ի բացակայության դեպքում դաշտի արժեքը դատարկ է |
| `IfBranch` | `(avium-if-branch :condition <e> :body <seq>)` | — |
| `While` | `(avium-while :condition <e> :body <seq>)` | — |
| `For` | `(avium-for :parameter <var> :begin <e> :end <e> :step <num> :body <seq>)` | — |
| `Call` | `(avium-call :callee "N" :arguments <e>...)` | — |
| `Return` | `(avium-return :value <e>)` | — |
| `ScalarType` | `(avium-scalar-type :name "REAL")` | `BOOL`/`TEXT` |
| `ArrayType` | `(avium-array-type :base <t> :size <e> կամ NIL)` | բաց զանգված՝ `NIL` |
| `Apply` | `(avium-apply :callee "N" :arguments <e>...)` | — |
| `Binary` | `(avium-binary :operation "OP" :left <e> :right <e>)` | `OP`-ը՝ `+`, `MOD`, `[]` և այլն |
| `Unary` | `(avium-unary :operation "OP" :operand <e>)` | — |
| `Variable` | `(avium-variable :name "N")` | — |
| `Text` | `(avium-text :value "S")` | — |
| `Number` | `(avium-number :value V)` | `V`-ն `std::format("{}", double)` |
| `Boolean` | `(avium-boolean :value T կամ NIL)` | `TRUE` → `T`, `FALSE` → `NIL` |

### 3.2. Արժեքների ձևաչափումը

- **Իդենտիֆիկատոր/անուն**՝ կրկնակի չակերտներով, առանց escape-ի։
- **Տեքստ**՝ կրկնակի չակերտներով, առանց escape-ի։ Քանի որ Scanner-ը
  տեքստի ներսում չի թույլատրում `"` և նոր տող, ներկա լեզվի համար
  ներկայացումը միանշանակ է։ `\`-ը մնում է որպես սովորական նիշ։
- **Թիվ**՝ `std::format("{}", value)`-ով, որը C++23-ում տալիս է կարճ,
  round-trip ապահովող տասնորդական ներկայացում։ `-0.0`, `inf`, `nan`-ը
  պահպանում են իրենց նշանը/արժեքը՝ ըստ `std::format`-ի։
- **Բուլյան**՝ `T` կամ `NIL`, ոչ `TRUE`/`FALSE`։
- **Գործողություն**՝ `formatters.hxx`-ի `Operation` ձևաչափով. `+`, `-`,
  `*`, `/`, `\`, `MOD`, `^`, `=`, `<>`, `>`, `>=`, `<`, `<=`, `AND`, `OR`,
  `NOT`, `&`, `[]`։
- **Տիպ**՝ `formatters.hxx`-ի `Type` ձևաչափով. `REAL`, `TEXT`, `BOOL`,
  `REAL[]` և այլն։ `ArrayType`-ը AstLisp-ում օգտագործում է առանձին
  `avium-array-type` ձևը, ոչ `REAL[]` լարը։

## 4. Նորմատիվ պահանջներ

1. `format(Node&)`-ը **ՊԱՐՏԱՎՈՐ Է** ճանաչի բոլոր `NodeKind`-ները և
   վերադարձնի համապատասխան ձևը։
2. `format`-ը **ՉՊԵՏՔ Է** նետի բացառություն վավեր AST-ի համար։
3. `format`-ը **ՉՊԵՏՔ Է** փոխի AST-ը կամ գլոբալ վիճակ։
4. Նույն AST-ի համար կրկնվող կանչը **ՊԱՐՏԱՎՈՐ Է** վերադարձնի նույն
   լարը։
5. Դաշտերի հերթականությունը **ՊԱՐՏԱՎՈՐ Է** լինի կայուն և նույնը՝
   բոլոր հանգույցների համար։
6. `emit`-ը **ՊԱՐՏԱՎՈՐ Է** ավարտի արտածումը ուղիղ մեկ `\n`-ով։
7. Դատարկ ծրագիրը **ՊԱՐՏԱՎՈՐ Է** արտածվի որպես
   `(avium-program :subroutines)`։
8. `NIL`-ը **ՊԱՐՏԱՎՈՐ Է** օգտագործվի միայն բացակայող կամընտրական
   դաշտի և `FALSE`-ի համար, ոչ դատարկ ցանկի։
9. Երկու տարբեր AST-ներ **ՉՊԵՏՔ Է** տան նույն ներկայացումը, բացի այն
   դեպքերից, երբ տարբերությունը միայն `line`/`id`-ն է (դրանք
   միտումնավոր բացակայում են)։
10. `AstLisp`-ը **ՉՊԵՏՔ Է** օգտագործի `SemanticModel`-ը կամ
    `SymbolTable`-ը. ներկայացումը զուտ շարահյուսական է։

## 5. Սխալների վարքը

- Վավեր AST-ի համար սխալ չկա։
- Անհայտ `NodeKind`-ը համարվում է ծրագրավորողի սխալ և կարող է
  ավարտվել `std::unreachable()`-ով. այն չպետք է հասնի արտադրական
  pipeline։
- `nullptr` ենթահանգույցը վավեր AST-ում չի հանդիպում. եթե հանդիպի,
  դա Parser-ի կամ ձեռքով կառուցված թեստի սխալ է, ոչ AstLisp-ի
  լեզվական ախտորոշում։
- `emit`-ի `std::ostream`-ի ձախողումը (օրինակ՝ փակ հոսք) չի
  մեկնաբանվում որպես Կեռասի սխալ. հոսքի վիճակը պատկանում է
  կանչողին։

## 6. Ինվարիանտներ

- Արտածումը միշտ մեկ ամբողջական S-expression է (բաց և փակ փակագծերի
  հավասարակշռություն)։
- Բոլոր ցուցակները բացվում և փակվում են նույն կարգով. չկա կախված
  դաշտերի արժեքներից, բացառությամբ կամընտրական դաշտերի։
- Տողի համարները և `NodeId`-ները չեն արտածվում։
- Տիպերի անունները մեծատառ են և համապատասխանում են լեզվին։
- Բուլյան արժեքը երկու հնարավոր ձև ունի՝ `T`/`NIL`։

## 7. Ճշտության չափանիշներ

### 7.1. Ֆունկցիոնալ

1. Բոլոր 20 ոչ-`Empty` հանգույցների ձևերը արտածվում են աղյուսակի համաձայն։
2. Դատարկ ծրագիրը, դատարկ `Sequence`-ը և բաց զանգվածը ճիշտ են։
3. Բոլոր գործողությունները և տիպերը ճիշտ են ձևաչափվում։
4. Դաշտերի հերթականությունը կայուն է, և արտածումը՝ դետերմինիստական։
5. `emit`-ը ավարտվում է ուղիղ մեկ նոր տողով։

### 7.2. Թեստերի մատրից

| Դեպք | Ինչ է ստուգվում | Թեստ |
|---|---|---|
| Դատարկ ծրագիր | `(avium-program :subroutines)` | `astlisp_test.cxx` |
| Սկալյար/զանգված տիպեր | `avium-scalar-type`, `avium-array-type` | `astlisp_test.cxx` |
| Արտահայտություններ և հրամաններ | `binary`, `unary`, `dim`, `let`, `if`, `while`, `for` | `astlisp_test.cxx` |
| Կանչեր և ինդեքս | `avium-call`, `avium-apply`, `[]` | `astlisp_test.cxx` |
| `RETURN` | `avium-return` | `astlisp_test.cxx` |
| Բոլոր հանգույցները | ամբողջական ծածկույթ | `astlisp_test.cxx` |
| Բուլյան/թիվ | `T`/`NIL`, կարճ round-trip թիվ | `astlisp_test.cxx` |
| Կրկնվող կանչ | նույն արտածումը | `astlisp_test.cxx` |
| `emit` | ուղիղ մեկ `\n` | `astlisp_test.cxx` |

### 7.3. Ընդունման ստուգում

```sh
ctest --test-dir build -R prunus.tests --output-on-failure
```

## 8. Ընթացիկ վիճակը և բացերը

Իրականացված է.

- բոլոր հանգույցների ձևաչափումը,
- բոլոր գործողությունների և տիպերի ներկայացումը,
- դատարկ ծրագրի/հաջորդականության/բաց զանգվածի ձևը,
- `emit`-ի մեկ տողով արտածումը,
- հիմնական unit թեստերը։

Բացեր և որոշումներ.

1. Տեքստը և անունները չեն escape-վում։ Ներկա լեզվում դա անվտանգ է
   (չկան `"` և նոր տող տեքստում), բայց եթե ապագայում ավելանան
   escape-ներ կամ Unicode-ի հատուկ նիշեր, ձևաչափը պետք է
   թարմացվի։
2. Թվի ձևաչափը կախված է `std::format`-ի իրականացումից. C++23-ի
   պահանջը round-trip է, բայց կոնկրետ տասնորդական տեսքը կարող է
   տարբերվել տարբեր ստանդարտ գրադարաններում։ Թեստերը պետք է
   խուսափեն չափազանց խիստ golden-ներից կամ ամրագրեն ընթացիկ
   վարքը։
3. `AstLisp`-ը չունի սխեմա կամ տարբերակի համար. ապագա
   փոփոխությունները պետք է ավելացնեն `:version` կամ նոր
   փաստաթուղթ։
4. `format`-ի ոչ-const API-ն կարող է դառնալ const, երբ կանչողները
   թույլ տան. դա չի փոխի արտածումը։

## 9. Հղումներ

- [`01-ast-spec.md`](01-ast-spec.md) — ծառի ձևը
- [`formatters.hxx`](../src/formatters.hxx) — տիպերի/գործողությունների
  ձևաչափումը
- [`11-driver-spec.md`](11-driver-spec.md) — `--emit-ast`-ի ապագա օգտագործումը
