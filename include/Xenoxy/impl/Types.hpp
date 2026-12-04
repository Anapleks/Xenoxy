#ifndef Types_hpp
#define Types_hpp
#include <string>
#include <vector>
#include <unordered_map>
#include <cstdint>
#include <iostream>
#include <variant>

namespace Xenoxy {
    enum class TypeType
    {
        // invalid
        None,
        // int, float, char, bool
        Primitive,
        // user defined classes
        Composite,
        // contains an array of given type
        Array,
    };

    std::ostream& operator<<(std::ostream& os, const TypeType& type);

    class TypeDef
    {
        private:
        // "" refers to this object, should contain offset 0
        // stores the offsets to different fields (if this type has any)
        // mapped recursively, ie field.field is accessible
        std::unordered_map<std::string, std::int64_t> offsets;

        // "" does not have typedef (unless type == TypeType::Array, then
        // it holds the type of which the array is made)
        // Stores the types of the different fields (if this type has any)
        // mapped recursively, ie field.field is accessible
        std::unordered_map<std::string, TypeDef*> types;

        // stores the size of this type in bytes
        std::int64_t size=0;

        public:
        // name of this type
        std::string name;

        // type of this TypeDef
        TypeType type;

        TypeDef(std::string name, TypeType type, size_t size=0);

        // returns the size of the type
        std::int64_t GetSize();

        // access TypeDef for given field
        TypeDef& operator[](const std::string& fieldName);

        // access offset for given field
        std::int64_t GetOffset(const std::string& fieldName);

        // adds a new field to this typeDef
        // if the new field is of a composite type, creates recursive mapping
        void AddField(std::string fieldName, TypeDef* type);

        // checks for a perfect match, checking if both the name, the field names and the offsets are equal
        // no need to check types due to the recursive mapping
        bool operator==(const TypeDef& other);
        bool operator!=(const TypeDef& other);

        void DebugPrint();

        static TypeDef MakeArray(TypeDef* type);
    };

    struct ObjectFlags
    {
        // set if object is unchangeable
        bool Imut=false;
        // set if binding is unchangeable
        bool Const=false;
        // set if object is not thread-safety tracked by StateManager,
        // default to false for local variables
        bool Untracked=false;
        // set if object is static (allocated once and kept separate)
        bool Static=false;
    };

    class ObjectInst
    {
        // when true ObjectInst owns all allocated objects in its data
        bool owning = false;

        // Type of this object
        // check type equality before assignment
        TypeDef* type;

        // Flags for this object (modification, lifetime)
        ObjectFlags flags;

        // how long array is (DO NOT USE FOR NON-ARRAYS)
        std::int64_t count;

        // pointer to the data directly
        void* data = nullptr;

        public:
        bool assignable = true;
        ObjectInst() = delete;
        ObjectInst(const ObjectInst& other);
        ObjectInst(ObjectInst&& other);
        ObjectInst(TypeDef* type, ObjectFlags flags, std::int64_t count=-1, bool owning = true);
        ~ObjectInst();

        // returns an ObjectInst object for the given fieldName,
        // supports field.field accessing
        ObjectInst operator[](const std::string&);

        // returns an ObjectInst object for the given index in an array,
        // throws error when attempting to index an ObjectInst that is not an array
        ObjectInst& GetArrayIdx(std::int64_t index) const;

        // returns pointer to this object's data field
        // to be run on ObjectInst objects for fields
        void* Get() const;

        std::int64_t Size() const;

        TypeDef* GetType() const;
        // void SetType(TypeDef* type);

        ObjectInst Cast(TypeDef* type);

        ObjectInst operator+(ObjectInst& other);
        ObjectInst operator-(ObjectInst& other);
        ObjectInst operator*(ObjectInst& other);
        ObjectInst operator/(ObjectInst& other);
        ObjectInst operator%(ObjectInst& other);
        ObjectInst operator!();

        ObjectInst operator==(ObjectInst& other);
        ObjectInst operator!=(ObjectInst& other);
        ObjectInst operator>=(ObjectInst& other);
        ObjectInst operator<=(ObjectInst& other);
        ObjectInst operator>(ObjectInst& other);
        ObjectInst operator<(ObjectInst& other);

        ObjectInst& operator=(const ObjectInst& other);

        // returns true when types match
        // bool TypeCheck(std::string typeName) const;
    };

    std::ostream& operator<<(std::ostream& os, const ObjectInst& inst);

    struct ObjectHolder
    {
        ObjectInst* obj = nullptr;
        ~ObjectHolder();
    };
    
    struct VariableSignature
    {
        // name of object
        std::string name;
        // type of object, can be array ([])
        std::string type;
        // type of underlying object, cannot be array
        std::string rawType;
        // object flags
        ObjectFlags flags{false, false, false, false};
        // marks if the object made will be an array
        bool isArray = false;
    };

    std::ostream& operator<<(std::ostream& os, const VariableSignature& sig);

    struct FunctionSignature
    {
        std::string name;
        std::string type;
        std::string rawType;
        ObjectFlags flags;
        std::vector<VariableSignature> parameters;
        bool isArray;
    };

    std::ostream& operator<<(std::ostream& os, const FunctionSignature& sig);

    struct ObjectRef
    {
        std::string name;
    };

    struct FunctionRef
    {
        std::string name;
    };
}

#endif