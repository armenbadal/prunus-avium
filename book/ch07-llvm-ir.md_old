# LLVM և կոդի գեներացիա

## Երկու պարզագույն օրինակ

Կոդի գեներատորը պետք է Կեռասի ծրագրից կառուցի LLVM IR-ի մոդուլ։ C++ իրականացման
տեսակետից՝ սեմանտիկ ստուգում անցած վերացական շարահյուսական ծառից պետք է կառուցել
`llvm::Module` օբյեկտ, որում Կեռասի ամեն մի ենթածրագրի համար ստեղծված է համարժեք
`llvm::Function` օբյեկտ։

Բայց մինչ բուն Կեռասի կոդի թարգմանությանը հասնելը, նախ երկու փոքր օրինակով
ծանոթանանք LLVM գրադարանի այն մի քանի առանցքային օբյեկտներին, որոնք
օգտագործվելու են կոդի գեներացիայի ամբողջ ընթացքում։

__Առաջին օրինակը.__ գրել C++ կոդ, որը LLVM գրադարանի օգտագործմամբ IR է գեներացնում
ամենապարզ Կեռաս ծրագրի համար։

```cerasus
SUB Main
END SUB
```

Ո՞րն է սրա համարժեք IR-ը։ Ես հաճախ մի հնարք եմ օգտագործում, որը շատ է օգնում LLVM
գրադարանի նրբություններն ու հնարավորությունները հասկանալու համար։ Այդ հնարքը հետևյալն
է. գրում եմ ծրագիրը Սի լեզվով (որպես մի պարզ լեզու), ապա `clang`-ով ստանում եմ դրա
IR-ը, հետո սկսում եմ C++-ով ծրագրավորել այդ IR-ը գեներացնող կոդը։

Ցուցադրեմ քայլ առ քայլ։ Վերը բերված Կեռաս ծրագրի Սի համարժեքը, որը գրել եմ `ex00.c`
ֆայլում, հետևյալն է.

```c
// Կեռաս ծրագրի մուտքի կետը
void cerasus_Main(void)
{}

// Սի ծրագրի մուտքի կետը, որում կանչվում
// է Կեռաս ծրագրի մուտքի կետը
int main(void)
{
    cerasus_Main();
    return 0;
}
```

Սրանից LLVM IR ստանալու համար պետք է `clang` գործիքը կիրառել հրամանային տողի `-S` և
`-emit-llvm` արգումենտներով։ Այսպես.

```bash
$ clang -S -emit-llvm -O0 -fno-ident -fno-pic ex00.c
```

Արդյունքում ստեղծվում է `ex00.ll` ֆայլը։ Դրա ճշգրիտ տեսքը կախված է `clang`-ի
տարբերակից և նպատակային համակարգից։ Օրինակ՝ x86-64 Linux-ում այն կունենա 
մոտավորապես հետևյալ բովանդակությունը։

```llvm
; ModuleID = 'ex00.c'
source_filename = "ex00.c"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-i128:128-f80:128-n8:16:32:64-S128"
target triple = "x86_64-pc-linux-gnu"

; Function Attrs: noinline nounwind optnone uwtable
define dso_local void @cerasus_Main() #0 {
  ret void
}

; Function Attrs: noinline nounwind optnone uwtable
define dso_local i32 @main() #0 {
  %1 = alloca i32, align 4
  store i32 0, ptr %1, align 4
  call void @cerasus_Main()
  ret i32 0
}

attributes #0 = { noinline nounwind optnone uwtable "frame-pointer"="all" "min-legal-vector-width"="0" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="x86-64" "target-features"="+cmov,+cx8,+fxsr,+mmx,+sse,+sse2,+x87" "tune-cpu"="generic" }

!llvm.module.flags = !{!0, !1, !2}

!0 = !{i32 1, !"wchar_size", i32 4}
!1 = !{i32 7, !"uwtable", i32 2}
!2 = !{i32 7, !"frame-pointer", i32 2}
```

Մի կողմ կթողնեմ այս տեքստում հայտնված հավելյալ ծառայողական տեղեկությունը
ու կկենտրոնանամ երկու ֆունկցիաների սահմանումների վրա։ Ահա Կեռասի `Main`
ենթածրագրի համարժեքը.

```llvm
define dso_local void @cerasus_Main() #0 {
  ret void
}
```

Եվ ահա Սի ծրագրի `main` ֆունկցիայի թարգմանությունը, որում կանչված է
`cerasus_Main`-ը։

```llvm
define dso_local i32 @main() #0 {
  %1 = alloca i32, align 4
  store i32 0, ptr %1, align 4
  call void @cerasus_Main()
  ret i32 0
}
```

Քանի որ `clang`-ը կանչվել է `-O0` (ոչ մի օպտիմիզացիա) արգումենտով, այս ֆունկցիայում
մնացել են որոշ ավելորդ հրահանգներ։ Բայց ինձ համար կարևորը `call void @cerasus_Main()`
տողի առկայությունն է։

Իհարկե, արհեստական բանականության գործիքներն օգտագործելով կարելի է նման արդյունք
ստանալ ու ավելի արագ առաջ գնալ։ Սակայն ես խորհուրդ եմ տալիս, գոնե LLVM համակարգին
ծանոթանալու փուլում, անպայման ձեռքով գրել կոդն ու փորձել պարզել ու հասկանալ ամեն
մի տողի ու արտահայտության իմաստը։

Ուրեմն, նպատակն արդեն ավելի հստակ է. C++-ով ու LLVM գրադարանների օգտագործմամբ գրել
մի ծրագիր, ասենք՝ `generate_ex00`, որի կատարումը կարտածի նույն (կամ գրեթե նույն)
արդյունքը, ինչ ստեղծել է `clang`-ը `-S -emit-llvm` արգումենտներով։ Պետք է ստեղծել
`llvm::Module` օբյեկտ, որում երկու `llvm::Function` օբյեկտներ են. մեկը
`cerasus_Main`-ի համար, մյուսը՝ `main`-ի։ Առաջինում Կեռասի ոչ մի հրաման չկա, իսկ
երկրորդում երկու հրահանգ է՝ `cerasus_Main()`-ի կանչը և `return 0`-ն։

Քանի որ սա պարզ, գծային վարժություն է, ամբողջ կոդը կգրեմ `main` ֆունկցիայում։

```c++
int main()
{
```

Առաջին ու ամենակարևոր LLVM օբյեկտը `LLVMContext`-ն է։ Սա, ինչպես երևում է անունից,
LLVM IR օբյեկտների ընդհանուր միջավայրն է. դրա հետ են կապված տիպերի ու
հաստատունների եզակի ներկայացումները, ախտորոշման (diagnostics) հնարավորությունները
և LLVM-ի ներքին որոշ ընդհանուր տվյալներ։ `LLVMContext`-ի կիրառությանը կհանդիպենք
շատ քայլերում ու ամեն մի կետում ես կնշեմ, թե այն ինչ տեղեկություն է տալիս։
Հիմա ընդամենը սահմանում եմ `context` օբյեկտը։

```c++
    llvm::LLVMContext context;
```

Հաջորդ կարևոր օբյեկտը `IRBuilder`-ն է։ Նորից անունը հուշում է, որ սա IR կառուցելու
համար է։ Այս օբյեկտի միջոցով են ստեղծվելու բոլոր IR հրահանգները, օրինակ, վերը
հիշատակված ֆունկցիայի կանչը և ֆունկցիայից արժեք վերադարձնող `return`-ը։ Սա էլ
սահմանեմ.

```c++
    llvm::IRBuilder<> builder{context};
```

Մոդուլը ֆունկցիաների, գլոբալ տվյալների, տիպերի ու մետատվյալների կոնտեյներ է։
Այն, ըստ էության, մոդելավորում է կոմպիլյացիայի միավորը։ `Module` օբյեկտ
ստեղծելիս պետք է տալ նրա անունը. սովորաբար դա այն ֆայլի անունն է, որի համար
կառուցվում է LLVM մոդուլը։ Պետք է տալ նաև տվյալ պահին օգտագործվող կոնտեքստը։

```c++
    llvm::Module module{"ex00", context};
    module.setTargetTriple(llvm::sys::getDefaultTargetTriple());
```

`setTargetTriple` մեթոդը սահմանում է թիրախային եռյակը, որը նկարագրում է
ճարտարապետությունը, օպերացիոն համակարգը և կատարման միջավայրը։ Առայժմ 
օգտագործել եմ ընթացիկ համակարգի `getDefaultTargetTriple`-ը. հետագայում, երբ 
կարիք լինի, կանդրադառնամ սրան։

Հիմա պետք է ստեղծեմ դատարկ մարմնով `cerasus_Main` ֆունկցիան։ Քանի որ այն ոչինչ չի
անում և վերադարձնում է `void`, նրա միակ basic block-ը կավարտվի
`ret void` հրահանգով։ Նախ պետք է ստեղծել `cerasus_Main`-ի տիպը. պարամետրեր չունի,
վերադարձնում է `void`։ LLVM տիպերի համակարգի `getVoidTy` ֆունկցիայով վերցնում եմ
`void` տիպը ներկայացնող օբյեկտի ցուցիչը՝ նշելով կոնտեքստը։ Հետո `FunctionType::get`
ֆունկցիայով կառուցում եմ իմ ֆունկցիայի տիպը։ Այստեղ `FunctionType::get`-ը ստանում է
միայն ֆունկցիայի վերադարձվող արժեքի տիպը և `false` արժեքը. վերջինս ցույց է տալիս,
որ այս ֆունկցիան վարիադիկ չէ։

```c++
    auto* voidTy = llvm::Type::getVoidTy(context);
    auto* cerasusMainFuncType = llvm::FunctionType::get(voidTy, false);
```

LLVM-ի ֆունկցիան ստեղծում եմ `Function::Create` ֆունկցիայով, որին տալիս եմ նախորդ
քայլում կառուցված ֆունկցիայի տիպը, կապակցման տեսակը, ֆունկցիայի անունը և այն
մոդուլի հղումը, որին պատկանում է ֆունկցիան։ `cerasus_Main`-ը կանչվելու է միայն այս
մոդուլի ներսում, ուստի ընտրում եմ `InternalLinkage` կապակցումը։

```c++
    auto* cerasusMainFunc = llvm::Function::Create(cerasusMainFuncType,
        llvm::Function::InternalLinkage, "cerasus_Main", module);
```

Հիմա պետք է `cerasus_Main` ֆունկցիայի մարմնում գրեմ միակ `ret void` հրահանգը։
Ֆունկցիայի մարմինը `BasicBlock`-ների շարք է։
`BasicBlock::Create`-ով ստեղծում եմ `cerasus_Main` ֆունկցիայի առաջին անանուն
բլոկը, ու `builder`-ին ասում եմ, որ այն դարձնի IR հրահանգները գրելու ընթացիկ կետ։

```c++
    auto* cerasusMainBegin = llvm::BasicBlock::Create(context, "", cerasusMainFunc);
    builder.SetInsertPoint(cerasusMainBegin);
```

Իսկ հետո `builder`-ի միջոցով ընթացիկ basic block-ում ավելացնում եմ `ret void`
հրահանգը։

```c++
    builder.CreateRetVoid();
```

Այս կետում `cerasus_Main` ֆունկցիան պատրաստ է։ Հաջորդը պետք է ստեղծեմ `main`
ֆունկցիան ու դրա մեջ կանչեմ `cerasus_Main`-ը։

C լեզվի այս `int`-ին `clang`-ի IR-ում համապատասխանում է `i32`, ուստի
կառուցում եմ `i32` տիպը։

```c++
    auto* int32Ty = llvm::Type::getInt32Ty(context);
    auto* siMainFuncType = llvm::FunctionType::get(int32Ty, false);
```

Քանի որ `main`-ը կառուցվելիք մոդուլի մուտքի կետն է, այսինքն՝ այն պետք է տեսանելի
լինի կապերի խմբագրին (linker-ին), `Function::Create`-ով ֆունկցիան ստեղծում եմ
`ExternalLinkage` պարամետրով։

```c++
    auto* siMainFunc = llvm::Function::Create(siMainFuncType,
        llvm::Function::ExternalLinkage, "main", module);
```

Հետո, ինչպես արեցի `cerasus_Main`-ի համար, ստեղծում եմ անանուն basic block և
`builder`-ին ասում եմ, որ դա է IR հրահանգները գրելու ընթացիկ տեղը։

```c++
    auto* siMainBegin = llvm::BasicBlock::Create(context, "", siMainFunc);
    builder.SetInsertPoint(siMainBegin);
```

Ֆունկցիաների կանչի համար `builder`-ն ունի `CreateCall` մեթոդը, որը ստանում է
կանչվող ֆունկցիան և `Value*`-երով ներկայացված արգումենտների շարքը։
Իմ դեպքում `cerasus_Main`-ի կանչն արգումենտներ չի սպասում։

```c++
    builder.CreateCall(cerasusMainFunc);
```

`main` ֆունկցիան պետք է վերադարձնի `i32` արժեք, տվյալ դեպքում՝ `0`։ Այս դեպքում
օգտագործում եմ `CreateRet` մեթոդը, որին փոխանցում եմ զրո հաստատունի ցուցիչը։

```c++
    auto* zero = builder.getInt32(0);
    builder.CreateRet(zero);
```

Արտաքուստ ամեն ինչ պատրաստ է, բայց ստեղծված կոդն արտածելուց առաջ ուզում եմ այն
ստուգել LLVM-ի ստանդարտ միջոցներով։ `llvm::verifyModule`-ը սպասում է ստուգվող
մոդուլի հղումը և այն հոսքը, որի վրա պետք է արտածել հայտնաբերված սխալների
հաղորդագրությունները։ Նրա պայմանագիրը մի փոքր անսովոր է. եթե մոդուլը ճիշտ է,
վերադարձնում է `false`, իսկ սխալի դեպքում՝ `true`։ Այդ պատճառով ստուգումը գրված է
հետևյալ կերպ։

```c++
    if( llvm::verifyModule(module, &llvm::errs()) )
        llvm::report_fatal_error("գեներացված մոդուլում սխալ կա");
```

Վերջապես, `llvm::outs` հոսքին արտածում եմ կառուցված մոդուլի տեքստային ներկայացումը։

```c++
    module.print(llvm::outs(), nullptr);

    return 0;
}
```

Լավ է։ Հիմա պետք է լրացնել LLVM-ի պահանջվող վերնագրային ֆայլերը, ծրագիրը պահել
`generate_ex00.cxx` ֆայլում, կոմպիլյացնել և դրա արտածումը գրել `ex00.ll` ֆայլում։

```bash
$ clang++ generate_ex00.cxx -o generate_ex00 $(llvm-config --cxxflags --ldflags --libs --system-libs core support)
$ ./generate_ex00 > ex00.ll
```

x86-64 Linux համակարգում կատարման արդյունքում ստանում եմ.

```llvm
; ModuleID = 'ex00'
source_filename = "ex00"
target triple = "x86_64-pc-linux-gnu"

define internal void @cerasus_Main() {
  ret void
}

define i32 @main() {
  call void @cerasus_Main()
  ret i32 0
}
```

Առաջին հայացքից արդյունքը շատ մոտ է `clang`-ով ստացվածին։ Դրա վարքը ստուգելու համար
գեներացված IR-ը կատարեմ LLVM IR-ի ինտերպրետատորով։

```bash
$ lli ex00.ll
```

Սխալներ չկան ու ոչինչ չի արտածվում։ Սա հենց սպասված արդյունքն է. չէ՞ որ մեր սկզբնական
ծրագիրը ոչինչ չէր անում, դատարկ `Main` ենթածրագիր էր։

Այս օրինակն իր դատարկ արդյունքով ինձ հնարավորություն տվեց ցուցադրելու LLVM IR
գեներացնելու առանցքային օբյեկտներն ու մեխանիզմները։ Հիմա, արդեն ծանոթ լինելով այս
գործիքներին, ցույց կտամ, թե ինչպես IR ստեղծել «Hello, world!» արտածող C ծրագրի
համար։ Այն գրել եմ `ex01.c` ֆայլում։

```c
#include <stdio.h>

int main(void)
{
    puts("Hello, world!");
    return 0;
}
```

Նորից `clang`-ին `-S` և `-emit-llvm` արգումենտները տալով ստանամ այս ծրագրի IR-ը։

```bash
$ clang -S -emit-llvm -O0 -fno-ident -fno-pic ex01.c
```

Ստացվելու է մոտավորապես հետևյալը (կախված կատարման համակարգից ու կոմպիլյատորի
տարբերակից): Այստեղ ես դեն եմ նետել այս պահին անկարևոր մետատվյալները, որպեսզի
կարողանամ ուշադրությունս կենտրոնացնել էական մանրամասների վրա։

```llvm
source_filename = "ex01.c"
target triple = "x86_64-pc-linux-gnu"

@.str = private unnamed_addr constant [14 x i8] c"Hello, world!\00", align 1

define dso_local i32 @main() #0 {
  %1 = alloca i32, align 4
  store i32 0, ptr %1, align 4
  %2 = call i32 @puts(ptr noundef @.str)
  ret i32 0
}

declare i32 @puts(ptr noundef) #1
```

Այս կոդում երկու նոր տարր կա։ Առաջինը գլոբալ տեքստային հաստատունի սահմանումն է,
երկրորդը՝ `puts` ֆունկցիայի հայտարարությունը։

Այս երկրորդ օրինակի կոդի գեներատորը գրելիս էլ ավելորդ անգամ չեմ կրկնի
արդեն ասվածը։ Ուրեմն, միանգամից սահմանում եմ անհրաժեշտ օբյեկտները.

```c++
int main()
{
    llvm::LLVMContext context;
    llvm::IRBuilder<> builder{context};
    llvm::Module module{"ex01g", context};
    module.setTargetTriple(llvm::sys::getDefaultTargetTriple());
```

Պետք է սահմանեմ գլոբալ տեքստային հաստատունը որպես 14 նիշերի զանգված։ «Hello,
world!» տեքստի 13 նիշերին այստեղ ավելանում է տողի ավարտը նշող զրոյական նիշը։
LLVM-ում նիշերը ներկայացվում են `i8` տիպով։ Ուրեմն նախ ստեղծում եմ `int8Ty` տիպը,
հետո դրա օգտագործմամբ՝ զանգվածի տիպը։

```c++
    llvm::IntegerType* int8Ty = llvm::Type::getInt8Ty(context);
    llvm::ArrayType* arrayTy = llvm::ArrayType::get(int8Ty, 14);
```

Հետո ստեղծում եմ «Hello, world!» տեքստային հաստատունը ներկայացնող օբյեկտը։
`getString`-ը լռելյայն ավելացնում է նաև ավարտի զրոյական նիշը։

```c++
    llvm::ConstantDataArray* hwText = llvm::ConstantDataArray::getString(context, "Hello, world!");
```

Հիմա արդեն կարող եմ սահմանել գլոբալ հաստատունը՝ վերը սահմանած զանգվածի տիպով ու
տեքստային հաստատունի արժեքով։ Այն ստեղծում եմ `new` գործողությամբ. մոդուլը դառնում է այս
օբյեկտի սեփականատերը և հետագայում ինքն է ոչնչացնում այն։

```c++
    llvm::GlobalVariable* hwStr = new llvm::GlobalVariable{module, arrayTy, true,
        llvm::GlobalValue::PrivateLinkage, hwText, "hw.str"};
```

Քանի որ տեքստն արտածելու համար `main` ֆունկցիայում կանչելու եմ `puts` ֆունկցիան,
այստեղ պետք է այն հայտարարեմ (տես `clang`-ի գեներացրած կոդի `declare i32 @puts...`
տողը)։

```c++
    llvm::IntegerType* int32Ty = llvm::Type::getInt32Ty(context);
    llvm::PointerType* ptrTy = builder.getPtrTy();
    llvm::FunctionType* putsType = llvm::FunctionType::get(int32Ty, {ptrTy}, false);
    llvm::Function* putsFunc = llvm::Function::Create(putsType,
        llvm::Function::ExternalLinkage, "puts", module);
```

Սա բավարար է `puts`-ի հայտարարության համար։ Հիմա կառուցում եմ `main` ֆունկցիան ու
միանգամից ավելացնում առաջին basic block-ը։

```c++
    llvm::FunctionType* mainType = llvm::FunctionType::get(int32Ty, false);
    llvm::Function* mainFunc = llvm::Function::Create(mainType,
        llvm::Function::ExternalLinkage, "main", module);
    llvm::BasicBlock* mainEntry = llvm::BasicBlock::Create(context, "", mainFunc);
    builder.SetInsertPoint(mainEntry);
```

Արդեն կարող եմ կանչել `puts`-ը՝ դրան կանչի արգումենտների ցուցակում տալով գլոբալ
տեքստային հաստատունը ներկայացնող փոփոխականի հասցեն։

```c++
    builder.CreateCall(putsFunc, {hwStr});
```

Վերջում վերադարձնում եմ `0` արժեքը։

```c++
    builder.CreateRet(builder.getInt32(0));
```

Ստուգում եմ, որ մոդուլը ճիշտ կառուցված լինի.

```c++
    if( llvm::verifyModule(module, &llvm::errs()) )
        llvm::report_fatal_error("գեներացված մոդուլում սխալ կա");
```

Եթե ամեն ինչ ճիշտ է, մոդուլը գրում եմ `ex01g.ll` ֆայլում։

```c++
    std::error_code ec;
    llvm::raw_fd_ostream fout{"ex01g.ll", ec, llvm::sys::fs::OF_None};
    if( ec )
        llvm::report_fatal_error("ելքային ֆայլը բացել չհաջողվեց");

    module.print(fout, nullptr);

    return 0;
}
```

Հիմա նորից պետք է այս ծրագիրը թարգմանել ու կատարել.

```bash
$ clang++ generate_ex01.cxx -o generate_ex01 $(llvm-config --cxxflags --ldflags --libs --system-libs core support)
$ ./generate_ex01
```

x86-64 Linux համակարգում ստացվում է հետևյալ բովանդակությամբ `ex01g.ll` ֆայլը.

```llvm
; ModuleID = 'ex01g'
source_filename = "ex01g"
target triple = "x86_64-pc-linux-gnu"

@hw.str = private constant [14 x i8] c"Hello, world!\00"

declare i32 @puts(ptr)

define i32 @main() {
  %1 = call i32 @puts(ptr @hw.str)
  ret i32 0
}
```

Ամեն ինչ ծանոթ է։ Կարելի է IR-ը կատարել LLVM IR-ի ինտերպրետատորով ու տեսնել
արդյունքը։

```bash
$ lli ex01g.ll
Hello, world!
```

Կարծում եմ, որ այս երկու օրինակներն արդեն ընդհանուր պատկերացում տվեցին այն մասին, 
թե ինչպես է կազմակերպվում LLVM IR կոդի գեներացիան։ Հաջորդիվ կսկսեմ պլանավորել ու 
իրականացնել վերացական շարահյուսական ծառից կոդ գեներացնելու մոդուլը։

## User subroutine-ների կանչերը

Երբ ծրագիրը պարունակում է մի քանի ենթածրագիր, `IRCodeGen`-ը նախ
հայտարարում է բոլոր `llvm::Function`-ները, ապա միայն գեներացնում է նրանց
մարմինները։ Այդ կարգը կարևոր է forward, recursive և mutual կանչերի համար.
կանչի պահին կանչվող ֆունկցիան արդեն գոյություն ունի մոդուլում, նույնիսկ եթե
նրա մարմինը դեռ չի գեներացվել։

Ամեն user subroutine ստանում է `avium.subroutine.<SymbolId>` անուն և
`InternalLinkage`։ `SymbolId`-ն ներքին նույնականացուցիչ է, ոչ հրատարակվող
ABI. նույն ծրագրի նույն compiler-ով IR-ը վերարտադրելի է, բայց ID-ները
կարող են փոխվել compiler-ի այլ տարբերակի կամ parse-ի այլ կարգի դեպքում։

Օրինակ, այս ծրագիրը.

```cerasus
SUB Add(x AS REAL, y AS REAL) AS REAL
  RETURN x + y
END SUB

SUB Main
  DIM result AS REAL
  LET result = Add(1, 2)
END SUB
```

գեներացնում է հետևյալ կառուցվածքով IR (մեջբերված է իրական ելքից).

```llvm
define internal double @avium.subroutine.6(double %0, double %1) {
entry:
  %return.slot = alloca double, align 8
  %y = alloca double, align 8
  %x = alloca double, align 8
  store double %0, ptr %x, align 8
  store double %1, ptr %y, align 8
  store double 0.000000e+00, ptr %return.slot, align 8
  br label %body

body:
  %x1 = load double, ptr %x, align 8
  %y2 = load double, ptr %y, align 8
  %add = fadd double %x1, %y2
  store double %add, ptr %return.slot, align 8
  br label %cleanup

cleanup:
  %return.value = load double, ptr %return.slot, align 8
  ret double %return.value
}
```

`Main`-ի մարմնում `Add(1, 2)`-ը դառնում է սովորական `call`.

```llvm
%0 = call double @avium.subroutine.6(double 1.000000e+00, double 2.000000e+00)
store double %0, ptr %result, align 8
```

`CALL`-ը գեներացվում է որպես `void` procedure call.

```llvm
call void @avium.subroutine.7()
```

իսկ `REAL`/`BOOL` վերադարձնող `Apply`-ը՝ անմիջական արժեքով։

```llvm
%value = call double @avium.subroutine.6(double %x, double %y)
```

Արգումենտները գեներացվում են ձախից աջ՝ հաջորդական ցիկլով, և միայն դրանից
հետո է ստեղծվում `call`-ը։ Այդ կարգը չի կարելի թողնել C++-ի
braced-init-list-ին, որովհետև այն չի երաշխավորում արգումենտների գնահատման
հերթականությունը։

Նախնական հայտարարումների շնորհիվ աշխատում են նաև.

- forward կանչերը, երբ callee-ն տեքստում սահմանված է caller-ից հետո,
- recursive կանչերը, օրինակ `Fact(n) = n * Fact(n - 1)`,
- mutual recursion-ը, օրինակ `IsEven` ↔ `IsOdd`։

Codegen-ը recursive կանչը չի inline անում. այն պարզապես ստեղծում է
`CallInst` դեպի արդեն հայտարարված `llvm::Function`-ը։ Դրա շնորհիվ
compiler-ի գեներացման ժամանակ անվերջ ռեկուրսիա չի առաջանում։

Այս փուլում կանչերի ABI-ն սահմանափակված է scalar արժեքներով.
`REAL → double`, `BOOL → i1`, procedure → `void`։ `TEXT`/զանգված
պարամետրերը, `TEXT` վերադարձը և builtin-ները դեռ վերադարձնում են
բացահայտ `Error` և կմիանան `TEXT`-ի ու զանգվածների փուլերում։

Կանչերի համար գործում են `tests/codegen_calls_test.cxx`-ի structural և
negative թեստերը, `tests/codegen_execution_test.cxx`-ի MCJIT թեստերը և
`prunus.lli.calls` smoke թեստը։
