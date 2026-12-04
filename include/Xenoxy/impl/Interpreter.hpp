#ifndef Interpreter_hpp
#define Interpreter_hpp
#include <string>
#include <stack>
#include <cstdint>
#include <bitset>
#include "Xenoxy/impl/Types.hpp"
#include "Xenoxy/impl/StateManager.hpp"
#include "Xenoxy/impl/TypeManager.hpp"

namespace Xenoxy
{
    struct NodeFrame
    {
        Node* node=nullptr;
        std::uint64_t idx=0;
        std::uint64_t endIdx=-1;
        bool popSID = false;
        bool exitSubscope = false;
    };

    struct Scope
    {
        std::int64_t scopeID;
        Function* function;
    };

    struct ControlFrame
    {
        std::int64_t popMax=0;
        // scopeId -> node
        std::bitset<2> stacks{0};
    };

    struct ExecutionObject
    {
        // actual ptr to object
        ObjectInst* obj=nullptr;
        // is set if the object is purely temporary
        bool isTemp=false;
        ExecutionObject(const ExecutionObject& other) = delete;
        ExecutionObject(ObjectInst* obj, bool isTemp) : obj(obj), isTemp(isTemp) {}
        ExecutionObject(ExecutionObject&& other);
        ~ExecutionObject();
    };

    struct ExecutionFrame
    {
        std::vector<size_t> stackIdxs;
        std::vector<ExecutionObject> results;
        size_t rootIdx;
        size_t filled=0;
    };

    class Interpreter {
        private:
        // performs test for whether the executionStack is meant to receive or send a request
        bool ExecutionStackTest();
        // adds result of expression evaluation into execution stack
        void AddResult(ObjectInst* val, bool isTemp);
        // pops following the rules set by the controlStack
        void PopStacks();
        // pops control stack, while keeping other stacks synchronised
        void ForcePopStacks();
        // creates an execution stack request and required node stack entry
        void CreateExecutionRequest(std::uint64_t resultCount, bool createSubscope=false);
        // performs checks to correctly get/create array type, also does correct for primitive types
        TypeDef* UseOrCreateTypeDef(VariableSignature VS);
        // creates a list of list n times, where each list has sizes[n] length, n=0 for the topmost list
        void CreateNDimMatrix(std::string primitiveType, std::vector<std::int64_t> sizes);
        public:
        StateManager* stateMgr=nullptr;
        TypeManager* typeMgr=nullptr;
        // scopes, basically rip stack
        std::stack<Scope> scopeStack;
        // node execution stack
        std::stack<NodeFrame> nodeFrameStack;
        // gathers results stack
        std::stack<ExecutionFrame> executionStack;
        ObjectInst Call(std::string functionName);
    };
}

#endif