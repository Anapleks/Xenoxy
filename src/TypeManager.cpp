#include "Xenoxy/impl/TypeManager.hpp"

namespace Xenoxy
{
    TypeManager::~TypeManager()
    {
        for( auto p : this->types)
        {
            delete p.second;
        }
    }

    TypeDef* TypeManager::AddTypeDef(TypeDef type)
    {
        TypeDef* typePtr = new TypeDef(type);
        auto iter = this->types.find(typePtr->name);
        if(iter != this->types.end())
        {
            delete typePtr;
            throw std::runtime_error("Type already defined");
        }

        this->types[typePtr->name] = typePtr;
        return typePtr;
    }

    TypeDef* TypeManager::GetTypeDef(std::string name)
    {
        auto iter = this->types.find(name);
        if(iter == this->types.end())
        {
            std::cout<<"TypeManager"<<std::endl;
            std::cout<<name<<std::endl;
            throw std::runtime_error("Invalid type name");
        }

        return iter->second;
    }

    ObjectInst* TypeManager::CreateObjectOfType(std::string name, ObjectFlags flags)
    {
        return new ObjectInst(this->GetTypeDef(name), flags, -1, true);
    }

    ObjectInst* TypeManager::CreateArrayOfType(std::string name, ObjectFlags flags, std::int64_t count)
    {
        return new ObjectInst(this->GetTypeDef(name), flags, count);
    }
}