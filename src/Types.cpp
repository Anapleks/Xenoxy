#include "Xenoxy/impl/Types.hpp"
#include <stdexcept>
#include <cstring>

#include "Xenoxy/impl/TypeDefs.hpp"

namespace Xenoxy {
    std::ostream& operator<<(std::ostream& os, const TypeType& type)
    {
        switch(type)
        {
            case TypeType::None:
                os<<"TypeType::None";
                break;
            case TypeType::Primitive:
                os<<"TypeType::Primitive";
                break;
            case TypeType::Composite:
                os<<"TypeType::Composite";
                break;
            case TypeType::Array:
                os<<"TypeType::Array";
                break;
            default:
                os<<"TypeType::Unknown";
                break;
        }
        return os;
    }

    TypeDef::TypeDef(std::string name, TypeType type, size_t size)
    : type(type), name(name), size(size) {
        this->offsets[""] = 0;
    }

    std::int64_t TypeDef::GetSize() { return this->size; }

    TypeDef& TypeDef::operator[](const std::string& fieldName)
    {
        auto iter = this->types.find(fieldName);
        if(iter == this->types.end())
        {
            std::cout<<"'"<<fieldName<<"'"<<std::endl;
            throw std::runtime_error("Invalid field");
        }

        return (*iter->second);
    }

    std::int64_t TypeDef::GetOffset(const std::string& fieldName)
    {
        auto iter = this->offsets.find(fieldName);
        if(iter == this->offsets.end())
        {
            throw std::runtime_error("Field does not exist");
        }

        return iter->second;
    }

        // this->types[fieldName] = type;
        // this->offsets[fieldName] = this->size;
        // if(type->type == TypeType::Primitive)
        // {
        //     this->size += type->size;
        //     return;
        // }

        // for(auto p : type->types)
        // {
        //     std::string newField = fieldName + "." + p.first;
        //     this->RecurTypeParser(newField, p.second);
        // }

    void TypeDef::AddField(std::string fieldName, TypeDef* type)
    {
        auto iter = this->offsets.find(fieldName);
        if(iter != this->offsets.end())
        {
            throw std::runtime_error("Field already exists");
        }

        if(type->type == TypeType::None)
        {
            throw std::runtime_error("Invalid TypeType");
        }
        if(this->type != TypeType::Composite)
        {
            throw std::runtime_error("Attempting to add field to not Composite Type");
        }

        for(auto& p : type->offsets)
        {

            std::string newName;
            if(p.first == "")
            {
                newName = fieldName;
                this->types[newName] = type;
            }
            else
            {
                
                newName = fieldName + "." + p.first;
                this->types[newName] = type->types[p.first];
            }
            this->offsets[newName] = p.second + this->size;
        }
        this->size += type->size;
    }

    bool TypeDef::operator==(const TypeDef& other)
    {
        if(this->offsets.size() != other.offsets.size())
        {
            return false;
        }

        for(auto p : this->offsets)
        {
            auto iter = other.offsets.find(p.first);
            if(iter == other.offsets.end())
            {
                return false;
            }

            if(p.second != iter->second)
            {
                return false;
            }
        }
        return true;
    }

    bool TypeDef::operator!=(const TypeDef& other)
    {
        return !(*this == other);
    }

    void TypeDef::DebugPrint()
    {
        std::cout<<this->name<<' '<<this->size<<std::endl;
        for(auto p: this->offsets)
        {
            std::cout<<p.first<<' '<<p.second<<std::endl;
        }
    }

    TypeDef TypeDef::MakeArray(TypeDef* type)
    {
        TypeDef arrayDef(type->name + "[]", TypeType::Array, type->GetSize());
        arrayDef.types.insert({"", type});
        return arrayDef;
    }

    // ***************************
    // Object Inst Implementations
    // ***************************

    ObjectInst::ObjectInst(TypeDef* type, ObjectFlags flags, std::int64_t count, bool owning)
    : type(type), flags(flags), count(count), owning(owning)
    {
        if(!this->owning) { return; }
        // std::cout<<"cont"<<std::endl;
        if(this->type->type != TypeType::Array)
        {
            data = malloc(this->type->GetSize());
        }
        else
        {
            data = malloc(sizeof(ObjectInst*) * count);
            for(size_t i = 0; i < count; i++)
            {
                ((ObjectInst**)data)[i] = new ObjectInst(&((*type)[""]), flags, 0, owning);
            }
        }
    }

    ObjectInst::ObjectInst(const ObjectInst& other)
    : type(other.type), flags(other.flags), count(other.count), owning(other.owning)
    {
        if(this->type->type == TypeType::None)
        {
            throw std::runtime_error("Copying from TypeType::None");
        }

        if(!owning)
        {
            this->data = other.data;
            return;
        }

        // std::cout<<"copy"<<std::endl;
        if(this->type->type != TypeType::Array)
        {
            size_t sizeofOther = other.type->GetSize();
            this->data = malloc(sizeofOther);
            memcpy(data, other.data, other.type->GetSize());
        }
        else
        {
            this->data = malloc(sizeof(ObjectInst*) * count);
            for(size_t i = 0; i < other.count; i++)
            {
                ((ObjectInst**)data)[i] = new ObjectInst(other.GetArrayIdx(i));
            }
        }
    }

    ObjectInst::ObjectInst(ObjectInst&& other)
    : type(other.type), flags(other.flags), count(other.count), owning(other.owning), data(other.data) {
        // std::cout<<"move"<<std::endl;
        other.owning = false;
    }

    ObjectInst::~ObjectInst()
    {
        if(!owning) { return; }
        if(this->type->type == TypeType::Array)
        {
            for(size_t i = 0; i < this->count; i++)
            {
                delete ((ObjectInst**)this->data)[i];
            }
        }
        free(this->data);
        this->data = nullptr;
    }

    ObjectInst ObjectInst::operator[](const std::string& fieldName)
    {
        TypeDef* childType = &(*this->type)[fieldName];
        if(childType == nullptr) { throw std::runtime_error("Child type is null"); }
        std::int64_t offset = this->type->GetOffset(fieldName);
        if(this->type->type != TypeType::Array) {
            ObjectInst subInst(childType, this->flags, -1, false);
            subInst.data = (void*)((std::int64_t)this->data + offset);
            return subInst;
        }

        throw std::runtime_error("Arrays not to be subscripted with '.'");
    }

    ObjectInst& ObjectInst::GetArrayIdx(const std::int64_t index) const
    {
        if(this->type->type != TypeType::Array)
        {
            throw std::runtime_error("Non-array being indexed");
        }
        if(index >= this->count || index < 0)
        {
            std::cout<<index<<' '<<this->count<<std::endl;
            throw std::runtime_error("Accessing invalid index");
        }
        
        std::int64_t offset = this->type->GetSize() * index;
        TypeDef TD = (*this->type)[""];
        return *((ObjectInst**)this->data)[index];
    }

    void* ObjectInst::Get() const
    {
        if(this->type->type != TypeType::Primitive) { std::cout<<this->type->name<<std::endl; throw std::runtime_error("Trying to get not primitive type"); }
        return this->data;
    }

    std::int64_t ObjectInst::Size() const
    {
        return this->count;
    }

    TypeDef* ObjectInst::GetType() const
    {
        return this->type;
    }

    // void ObjectInst::SetType(TypeDef* type)
    // {
    //     this->type = type;
    //     free(this->data);
    //     this->data = malloc(this->type->GetSize());
    // }

    ObjectInst ObjectInst::Cast(TypeDef* type)
    {
        ObjectInst ret = ObjectInst(type, ObjectFlags{false, false, false, false});
        if(this->type->name == type->name)
        {
            ret = *this;
        }
        else if(this->type->name == integerTypeName && type->name == booleanTypeName)
        {
            *(bool*)ret.Get() = static_cast<bool>(*(std::int64_t*)this->Get());
        }
        else if(this->type->name == floatingPointTypeName && type->name == booleanTypeName)
        {
            *(bool*)ret.Get() = static_cast<bool>(*(double*)this->Get());
        }
        else if(this->type->name == booleanTypeName && type->name == integerTypeName)
        {
            *(std::int64_t*)ret.Get() = static_cast<std::int64_t>(*(bool*)this->Get());
        }
        else if(this->type->name == floatingPointTypeName && type->name == integerTypeName)
        {
            *(std::int64_t*)ret.Get() = static_cast<std::int64_t>(*(double*)this->Get());
        }
        else if(this->type->name == booleanTypeName && type->name == floatingPointTypeName)
        {
            *(double*)ret.Get() = static_cast<double>(*(bool*)this->Get());
        }
        else if(this->type->name == integerTypeName && type->name == floatingPointTypeName)
        {
            *(double*)ret.Get() = static_cast<double>(*(std::int64_t*)this->Get());
        }

        return ret;
    }

    ObjectInst ObjectInst::operator+(ObjectInst& other)
    {
        if(!(this->type->name == other.type->name))
        {
            throw std::runtime_error("operator+ type mismatch");
        }

        if(this->type->name == integerTypeName)
        {
            ObjectInst ret = ObjectInst(this->type, ObjectFlags{false, false, false, false});
            *(std::int64_t*)ret.Get() = *(std::int64_t*)this->Get() + *(std::int64_t*)other.Get();
            return ret;
        }
        else if(this->type->name == floatingPointTypeName)
        {
            ObjectInst ret = ObjectInst(this->type, ObjectFlags{false, false, false, false});
            *(double*)ret.Get() = *(double*)this->Get() + *(double*)other.Get();
            return ret;
        }
        else if(this->type->name == booleanTypeName)
        {
            ObjectInst ret = ObjectInst(this->type, ObjectFlags{false, false, false, false});
            *(bool*)ret.Get() = *(bool*)this->Get() + *(bool*)other.Get();
            return ret;
        }
        throw std::runtime_error("operator+ invalid type");
    }
    
    ObjectInst ObjectInst::operator-(ObjectInst& other)
    {
        if(!(this->type->name == other.type->name))
        {
            throw std::runtime_error("operator- type mismatch");
        }

        if(this->type->name == integerTypeName)
        {
            ObjectInst ret = ObjectInst(this->type, ObjectFlags{false, false, false, false});
            *(std::int64_t*)ret.Get() = *(std::int64_t*)this->Get() - *(std::int64_t*)other.Get();
            return ret;
        }
        else if(this->type->name == floatingPointTypeName)
        {
            ObjectInst ret = ObjectInst(this->type, ObjectFlags{false, false, false, false});
            *(double*)ret.Get() = *(double*)this->Get() - *(double*)other.Get();
            return ret;
        }
        throw std::runtime_error("operator- invalid type");
    }
    
    ObjectInst ObjectInst::operator*(ObjectInst& other)
    {
        if(!(this->type->name == other.type->name))
        {
            throw std::runtime_error("operator* type mismatch");
        }

        if(this->type->name == integerTypeName)
        {
            ObjectInst ret = ObjectInst(this->type, ObjectFlags{false, false, false, false});
            *(std::int64_t*)ret.Get() = *(std::int64_t*)this->Get() * *(std::int64_t*)other.Get();
            return ret;
        }
        else if(this->type->name == floatingPointTypeName)
        {
            ObjectInst ret = ObjectInst(this->type, ObjectFlags{false, false, false, false});
            *(double*)ret.Get() = *(double*)this->Get() * *(double*)other.Get();
            return ret;
        }

        throw std::runtime_error("operator* Invalid type");
    }
    
    ObjectInst ObjectInst::operator/(ObjectInst& other)
    {
        if(!(this->type->name == other.type->name))
        {
            throw std::runtime_error("operator/ type mismatch");
        }

        if(this->type->name == integerTypeName)
        {
            ObjectInst ret = ObjectInst(this->type, ObjectFlags{false, false, false, false});
            *(std::int64_t*)ret.Get() = *(std::int64_t*)this->Get() / *(std::int64_t*)other.Get();
            return ret;
        }
        else if(this->type->name == floatingPointTypeName)
        {
            ObjectInst ret = ObjectInst(this->type, ObjectFlags{false, false, false, false});
            *(double*)ret.Get() = *(double*)this->Get() / *(double*)other.Get();
            return ret;
        }
        throw std::runtime_error("operator/ invalid type");
    }
    
    ObjectInst ObjectInst::operator%(ObjectInst& other)
    {
        if(!(this->type->name == other.type->name))
        {
            throw std::runtime_error("operator% type mismatch");
        }

        if(this->type->name == integerTypeName)
        {
            ObjectInst ret = ObjectInst(this->type, ObjectFlags{false, false, false, false});
            *(std::int64_t*)ret.Get() = *(std::int64_t*)this->Get() % *(std::int64_t*)other.Get();
            return ret;
        }
        throw std::runtime_error("Invalid type");
    }

    ObjectInst ObjectInst::operator!()
    {
        if(this->type->name != booleanTypeName)
        {
            std::cout<<this->type->name<<std::endl;
            throw std::runtime_error("operator! invalid type");
        }

        ObjectInst ret = ObjectInst(this->type, ObjectFlags{false, false, false, false});
        *(bool*)ret.Get() = !*(bool*)this->Get();
        return ret;
    }

    ObjectInst ObjectInst::operator==(ObjectInst& other)
    {
        if(!(this->type->name == other.type->name))
        {
            throw std::runtime_error("operator== type mismatch");
        }

        if(this->type->name == integerTypeName)
        {
            ObjectInst ret = ObjectInst(this->type, ObjectFlags{false, false, false, false});
            *(std::int64_t*)ret.Get() = (std::int64_t)(*(std::int64_t*)this->Get() == *(std::int64_t*)other.Get());
            return ret;
        }
        else if(this->type->name == floatingPointTypeName)
        {
            ObjectInst ret = ObjectInst(this->type, ObjectFlags{false, false, false, false});
            *(std::int64_t*)ret.Get() = (std::int64_t)(*(double*)this->Get() == *(double*)other.Get());
            return ret;
        }
        else if(this->type->name == booleanTypeName)
        {
            ObjectInst ret = ObjectInst(this->type, ObjectFlags{false, false, false, false});
            *(bool*)ret.Get() = *(bool*)this->Get() == *(bool*)other.Get();
            return ret;
        }
        throw std::runtime_error("operator== invalid type");
    }

    ObjectInst ObjectInst::operator!=(ObjectInst& other)
    {
        if(!(this->type->name == other.type->name))
        {
            throw std::runtime_error("operator== type mismatch");
        }

        if(this->type->name == integerTypeName)
        {
            ObjectInst ret = ObjectInst(this->type, ObjectFlags{false, false, false, false});
            *(std::int64_t*)ret.Get() = (std::int64_t)(*(std::int64_t*)this->Get() != *(std::int64_t*)other.Get());
            return ret;
        }
        else if(this->type->name == floatingPointTypeName)
        {
            ObjectInst ret = ObjectInst(this->type, ObjectFlags{false, false, false, false});
            *(std::int64_t*)ret.Get() = (std::int64_t)(*(double*)this->Get() != *(double*)other.Get());
            return ret;
        }
        else if(this->type->name == booleanTypeName)
        {
            ObjectInst ret = ObjectInst(this->type, ObjectFlags{false, false, false, false});
            *(bool*)ret.Get() = *(bool*)this->Get() != *(bool*)other.Get();
            return ret;
        }
        throw std::runtime_error("operator!= invalid type");
    }

    ObjectInst ObjectInst::operator>=(ObjectInst& other)
    {
        if(!(this->type->name == other.type->name))
        {
            throw std::runtime_error("operator>= type mismatch");
        }

        if(this->type->name == integerTypeName)
        {
            ObjectInst ret = ObjectInst(this->type, ObjectFlags{false, false, false, false});
            *(std::int64_t*)ret.Get() = (std::int64_t)(*(std::int64_t*)this->Get() >= *(std::int64_t*)other.Get());
            return ret;
        }
        else if(this->type->name == floatingPointTypeName)
        {
            ObjectInst ret = ObjectInst(this->type, ObjectFlags{false, false, false, false});
            *(std::int64_t*)ret.Get() = (std::int64_t)(*(double*)this->Get() >= *(double*)other.Get());
            return ret;
        }
        else if(this->type->name == booleanTypeName)
        {
            ObjectInst ret = ObjectInst(this->type, ObjectFlags{false, false, false, false});
            *(bool*)ret.Get() = *(bool*)this->Get() >= *(bool*)other.Get();
            return ret;
        }
        throw std::runtime_error("operator>= invalid type");
    }

    ObjectInst ObjectInst::operator<=(ObjectInst& other)
    {
        if(!(this->type->name == other.type->name))
        {
            throw std::runtime_error("operator<= type mismatch");
        }

        if(this->type->name == integerTypeName)
        {
            ObjectInst ret = ObjectInst(this->type, ObjectFlags{false, false, false, false});
            *(std::int64_t*)ret.Get() = (std::int64_t)(*(std::int64_t*)this->Get() <= *(std::int64_t*)other.Get());
            return ret;
        }
        else if(this->type->name == floatingPointTypeName)
        {
            ObjectInst ret = ObjectInst(this->type, ObjectFlags{false, false, false, false});
            *(std::int64_t*)ret.Get() = (std::int64_t)(*(double*)this->Get() <= *(double*)other.Get());
            return ret;
        }
        else if(this->type->name == booleanTypeName)
        {
            ObjectInst ret = ObjectInst(this->type, ObjectFlags{false, false, false, false});
            *(bool*)ret.Get() = *(bool*)this->Get() <= *(bool*)other.Get();
            return ret;
        }
        throw std::runtime_error("operator<= invalid type");
    }

    ObjectInst ObjectInst::operator>(ObjectInst& other)
    {
        if(!(this->type->name == other.type->name))
        {
            throw std::runtime_error("operator> type mismatch");
        }

        if(this->type->name == integerTypeName)
        {
            ObjectInst ret = ObjectInst(this->type, ObjectFlags{false, false, false, false});
            *(std::int64_t*)ret.Get() = (std::int64_t)(*(std::int64_t*)this->Get() > *(std::int64_t*)other.Get());
            return ret;
        }
        else if(this->type->name == floatingPointTypeName)
        {
            ObjectInst ret = ObjectInst(this->type, ObjectFlags{false, false, false, false});
            *(std::int64_t*)ret.Get() = (std::int64_t)(*(double*)this->Get() > *(double*)other.Get());
            return ret;
        }
        else if(this->type->name == booleanTypeName)
        {
            ObjectInst ret = ObjectInst(this->type, ObjectFlags{false, false, false, false});
            *(bool*)ret.Get() = *(bool*)this->Get() > *(bool*)other.Get();
            return ret;
        }
        throw std::runtime_error("Invalid type");
    }

    ObjectInst ObjectInst::operator<(ObjectInst& other)
    {
        if(!(this->type->name == other.type->name))
        {
            throw std::runtime_error("operator< type mismatch");
        }

        if(this->type->name == integerTypeName)
        {
            ObjectInst ret = ObjectInst(this->type, ObjectFlags{false, false, false, false});
            *(std::int64_t*)ret.Get() = (std::int64_t)(*(std::int64_t*)this->Get() < *(std::int64_t*)other.Get());
            return ret;
        }
        else if(this->type->name == floatingPointTypeName)
        {
            ObjectInst ret = ObjectInst(this->type, ObjectFlags{false, false, false, false});
            *(std::int64_t*)ret.Get() = (std::int64_t)(*(double*)this->Get() < *(double*)other.Get());
            return ret;
        }
        else if(this->type->name == booleanTypeName)
        {
            ObjectInst ret = ObjectInst(this->type, ObjectFlags{false, false, false, false});
            *(bool*)ret.Get() = *(bool*)this->Get() < *(bool*)other.Get();
            return ret;
        }
        throw std::runtime_error("operator< invalid type");
    }

    ObjectInst& ObjectInst::operator=(const ObjectInst& other)
    {
        if(&other == this) { return *this; }
        if(other.type->name != this->type->name)
        {
            std::cout<<other.type->name<<' '<<this->type->name<<std::endl;
            throw std::runtime_error("Type mismatch on assignment");
        }

        if(this->type->type == TypeType::Array)
        {
            if(this->count == other.count)
            {
                ObjectInst** objArray = (ObjectInst**)this->data;
                for(size_t i=0; i<other.count; i++)
                {
                    delete objArray[i];
                    objArray[i] = new ObjectInst(other.GetArrayIdx(i)); 
                }
            }
            else
            {
                // std::cout<<"operator="<<std::endl;
                ObjectInst** newObjArray = (ObjectInst**)malloc(other.count * sizeof(ObjectInst*));
                for(size_t i=0; i<other.count; i++)
                {
                    newObjArray[i] = new ObjectInst(other.GetArrayIdx(i)); 
                }

                ObjectInst** currObjArray = (ObjectInst**)this->data;
                std::int64_t oldCount = other.count;

                for(size_t i=0; i<this->count; i++)
                {
                    delete currObjArray[i];
                    currObjArray[i] = 0;
                }
                free(this->data);
                this->data = (void*)newObjArray;
                this->count = oldCount;
            }
        }
        else
        {
            memcpy(this->data, other.data, this->type->GetSize());
        }
        return *this;
    }

    std::ostream& operator<<(std::ostream& os, const ObjectInst& inst)
    {
        if(inst.GetType()->type == TypeType::None)
        {
            os<<"None";
            return os;
        }
        os<<inst.GetType()->name<<' ';

        if(inst.GetType()->name == integerTypeName)
        {
            os<<*(std::int64_t*)inst.Get();
        }
        else if(inst.GetType()->name == floatingPointTypeName)
        {
            os<<*(double*)inst.Get();
        }
        else if(inst.GetType()->name == booleanTypeName)
        {
            std::string value = *(bool*)inst.Get() ? "True" : "False";
            os<<value;
        }
        else
        {
            if(inst.GetType()->type == TypeType::Array)
            {
                os<<inst.Size();
                os<<" {";
                bool printed = false;
                for(size_t i=0; i<inst.Size(); i++)
                {
                    if(printed) { os<<", "; }
                    os<<inst.GetArrayIdx(i);
                    printed = true;
                }
                os<<"}";
            }
        }
        return os;
    }

    ObjectHolder::~ObjectHolder()
    {
        delete this->obj;
    }
}
