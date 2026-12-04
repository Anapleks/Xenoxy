#include <Xenoxy/impl/TypeManager.hpp>

int main() {
    Xenoxy::TypeManager typeMgr;
    Xenoxy::TypeDef type1("int", Xenoxy::TypeType::Primitive, 8);
    Xenoxy::TypeDef* type1Ptr1 = typeMgr.AddTypeDef(type1);
    Xenoxy::TypeDef* type1Ptr2 = typeMgr.GetTypeDef("int");
    typeMgr.AddTypeDef(Xenoxy::TypeDef::MakeArray(type1Ptr2));
    type1Ptr1->DebugPrint();
    type1Ptr2->DebugPrint();

    Xenoxy::TypeDef type2("class1", Xenoxy::TypeType::Composite);
    type2.AddField("test", type1Ptr2);
    type2.AddField("test2", type1Ptr2);
    typeMgr.AddTypeDef(type2);
    Xenoxy::TypeDef* type2Ptr2 = typeMgr.GetTypeDef("class1");
    type2Ptr2->DebugPrint();

    Xenoxy::TypeDef type3("class2", Xenoxy::TypeType::Composite);
    type3.AddField("test3", type2Ptr2);
    type3.AddField("test4", type2Ptr2);
    type3.AddField("test5", type1Ptr2);
    typeMgr.AddTypeDef(type3);
    Xenoxy::TypeDef* type3Ptr2 = typeMgr.GetTypeDef("class2");
    type3Ptr2->DebugPrint();
 
    typeMgr.AddTypeDef(Xenoxy::TypeDef::MakeArray(type3Ptr2));

    if(*(type3Ptr2) == *typeMgr.GetTypeDef("class2[]"))
    {
        throw std::runtime_error("Invalid type equality of class2 == class2[]");
    }


    Xenoxy::ObjectInst* object = typeMgr.CreateArrayOfType("int[]", Xenoxy::ObjectFlags{false, false, false, false}, 5);
    std::cout<<object<<std::endl;
    Xenoxy::ObjectInst* one = typeMgr.CreateObjectOfType("int", {false, false, false, false});
    *(std::int64_t*)(one->Get()) = 1;
    object->GetArrayIdx(0) = *one;
    std::cout<<one<<std::endl;
    Xenoxy::ObjectInst* two = typeMgr.CreateArrayOfType("int[]", {false, false, false, false}, 3);
    *two = *object;

    std::cout<<object<<std::endl;
}