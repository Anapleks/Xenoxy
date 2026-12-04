#include "Xenoxy/impl/Interpreter.hpp"
#include <iostream>

#include "Xenoxy/impl/TypeDefs.hpp"

namespace Xenoxy
{
    ExecutionObject::ExecutionObject(ExecutionObject&& other)
    : obj(other.obj), isTemp(other.isTemp)
    {
        other.obj = nullptr;
    }

    ExecutionObject::~ExecutionObject()
    {
        if(this->isTemp) { delete this->obj; }
    }

    void Interpreter::PopStacks()
    {
        if(this->nodeFrameStack.top().popSID)
        {
            this->stateMgr->DeleteScope(this->scopeStack.top().scopeID);
            this->scopeStack.pop();
        }
        if(this->nodeFrameStack.top().exitSubscope) { this->stateMgr->LeaveSubscope(this->scopeStack.top().scopeID); }
        this->nodeFrameStack.pop();
    }

    void Interpreter::ForcePopStacks()
    {
        while(!this->nodeFrameStack.top().popSID)
        {
            if(this->nodeFrameStack.top().exitSubscope) { this->stateMgr->LeaveSubscope(this->scopeStack.top().scopeID); }
            this->nodeFrameStack.pop();
        }
        this->PopStacks();
    }

    bool Interpreter::ExecutionStackTest()
    {
        return (this->executionStack.size() == 0
                || (this->executionStack.size() > 0
                && this->executionStack.top().filled != this->executionStack.top().stackIdxs.size()));
    }

    void Interpreter::AddResult(ObjectInst* val, bool isTemp)
    {
        for(size_t i = 0; i < this->executionStack.top().stackIdxs.size(); i++)
        {
            if(this->executionStack.top().stackIdxs[i] == this->nodeFrameStack.size())
            {
                this->executionStack.top().results.push_back(ExecutionObject{val, false});
                this->executionStack.top().results[this->executionStack.top().filled].isTemp = isTemp;
                this->executionStack.top().filled++;
                break;
            }
        }
    }

    void Interpreter::CreateExecutionRequest(std::uint64_t resultCount, bool createSubscope)
    {
        std::int64_t idx = this->nodeFrameStack.top().idx;
        Node* rootNode = this->nodeFrameStack.top().node;
        std::vector<size_t> idxs = {};
        for(size_t i = 0; i < resultCount; i++)
        {
            idxs.push_back(this->nodeFrameStack.size()+1);
        }
        this->executionStack.push(ExecutionFrame{
            idxs,
            {},
            this->nodeFrameStack.size()
        });

        if(rootNode->subNodes[idx]->subNodes.size() < resultCount)
        {
            // std::cout<<rootNode->subNodes[idx]->subNodes.size()<<std::endl;
            throw std::runtime_error("Invalid createExecutionRequest subNodes size");
        }

        this->nodeFrameStack.push(NodeFrame{
            rootNode->subNodes[idx],
            0,
            resultCount,
            false,
            createSubscope
        });

    }

    TypeDef* Interpreter::UseOrCreateTypeDef(VariableSignature VS)
    {
        TypeDef* VSTD = this->typeMgr->GetTypeDef(VS.rawType);
        if(VS.isArray)
        {
            while(VSTD->name != VS.type)
            try
            {
                TypeDef arrType = TypeDef::MakeArray(VSTD);
                this->typeMgr->AddTypeDef(arrType);
                VSTD = this->typeMgr->GetTypeDef(arrType.name);
            }
            catch(const std::runtime_error& e)
            {
                VSTD = this->typeMgr->GetTypeDef(VSTD->name + "[]");
            }
        }
        return VSTD;
    }

    void Interpreter::CreateNDimMatrix(std::string primitiveType, std::vector<std::int64_t> sizes)
    {
        TypeDef* TD = this->typeMgr->GetTypeDef(primitiveType);
        std::vector<TypeDef*> neededTypedefs(sizes.size() + 1);
        ObjectInst* res = nullptr;
        ObjectInst* res2 = nullptr;
        for(size_t i=0; i < sizes.size(); i++)
        {
            // generate all TypeDef's for all the layers
            neededTypedefs[sizes.size() - i] = TD;
            try
            {
                TypeDef arrType = TypeDef::MakeArray(TD);
                this->typeMgr->AddTypeDef(arrType);
                TD = this->typeMgr->GetTypeDef(arrType.name);
            }
            catch(const std::runtime_error& e)
            {
                TD = this->typeMgr->GetTypeDef(TD->name + "[]");
            }
        }
        neededTypedefs[0] = TD;

        res2 = new ObjectInst(neededTypedefs[sizes.size()], ObjectFlags{false, false, false, false});
        for(std::int64_t i=sizes.size() - 1; i >= 0; i--)
        {
            res = new ObjectInst(neededTypedefs[i], ObjectFlags{false, false, false, false}, sizes[i]);

            for(size_t j=0; j<sizes[i]; j++)
            {
                res->GetArrayIdx(j) = *res2;
            }
            delete res2;
            res2 = res;
        }
        this->executionStack.pop();
        this->AddResult(res2, true);
        return;
    }

    ObjectInst Interpreter::Call(std::string functionName)
    {
        // std::cout<<functionName<<std::endl;

        if(this->stateMgr == nullptr) { throw std::runtime_error("Interpreter does not have access to State Manager"); }
        Function* rootFunc = this->stateMgr->G_GetFunction(functionName);
        if(rootFunc == nullptr) { throw std::runtime_error("Called function does not exist"); }

        FunctionRef ref;
        ref.name = rootFunc->signature.name;

        std::int64_t sid = this->stateMgr->CreateScope(ref);
        this->scopeStack.push(Scope{sid, rootFunc});
        this->nodeFrameStack.push(NodeFrame{rootFunc->scopeEAST, 0, -1ULL, true, false});

        TypeDef* rootType = this->UseOrCreateTypeDef(VariableSignature{
            rootFunc->signature.name,
            rootFunc->signature.type,
            rootFunc->signature.rawType,
            rootFunc->signature.flags,
            rootFunc->signature.isArray
        });
        ObjectInst* lastReturn;
        if(!rootFunc->signature.isArray) { lastReturn = this->typeMgr->CreateObjectOfType(rootFunc->signature.type, rootFunc->signature.flags); }
        else { lastReturn = this->typeMgr->CreateArrayOfType(rootFunc->signature.type, rootFunc->signature.flags, 0); }
        bool returning = false;

        // execute until out of all possible scopes/statements/expression
        while(this->nodeFrameStack.size() > 0)
        {
            if(this->executionStack.size() > 100)
            {
                throw std::runtime_error("Too deep bough");
            }
            if(this->nodeFrameStack.top().idx >= this->nodeFrameStack.top().node->subNodes.size()
               || this->nodeFrameStack.top().idx >= this->nodeFrameStack.top().endIdx)
            {
                this->PopStacks();
                continue;
            }
            std::int64_t idx = this->nodeFrameStack.top().idx;
            Node* rootNode = this->nodeFrameStack.top().node;

            // std::cout<<"Type="<<rootNode->subNodes[idx]->type
            //          <<", nodeFrameSize="<<this->nodeFrameStack.size()
            //          <<", executionSize="<<this->executionStack.size()
            //          <<", subSize="<<this->nodeFrameStack.top().node->subNodes.size()
            //          <<", popSID="<<this->nodeFrameStack.top().popSID
            //          <<", idx="<<this->nodeFrameStack.top().idx<<std::endl;
            // std::cout<<*this->stateMgr<<std::endl;
            if(rootNode->subNodes[idx]->type == NodeType::Expr_IntLiteral)
            {
                ObjectInst* inst = this->typeMgr->CreateObjectOfType(
                    integerTypeName,
                    ObjectFlags{false, false, false, false}
                );
                *(std::int64_t*)inst->Get() = std::get<std::int64_t>(rootNode->subNodes[idx]->data);
                inst->assignable = false;
                this->AddResult(inst, true);
            }
            else if(rootNode->subNodes[idx]->type == NodeType::Expr_FloatLiteral)
            {
                ObjectInst* inst = this->typeMgr->CreateObjectOfType(
                    floatingPointTypeName,
                    ObjectFlags{false, false, false, false}
                );
                *(double*)inst->Get() = std::get<double>(rootNode->subNodes[idx]->data);
                inst->assignable = false;

                this->AddResult(inst, true);
            }
            else if(rootNode->subNodes[idx]->type == NodeType::Expr_Array)
            {
                if(this->ExecutionStackTest())
                {
                    this->CreateExecutionRequest(rootNode->subNodes[idx]->subNodes.size());
                    continue;
                }

                if(this->executionStack.top().results.size() == 0)
                {
                    throw std::runtime_error("Empty results");
                }
                TypeDef* VSTD = this->typeMgr->GetTypeDef(this->executionStack.top().results[0].obj->GetType()->name);
                try
                {
                    TypeDef arrType = TypeDef::MakeArray(VSTD);
                    this->typeMgr->AddTypeDef(arrType);
                    VSTD = this->typeMgr->GetTypeDef(arrType.name);
                }
                catch(const std::runtime_error& e)
                {
                    VSTD = this->typeMgr->GetTypeDef(VSTD->name + "[]");
                }

                ObjectInst* inst = this->typeMgr->CreateArrayOfType(
                    VSTD->name,
                    ObjectFlags{false, false, false, false},
                    rootNode->subNodes[idx]->subNodes.size()
                );
                for(size_t i = 0; i < this->executionStack.top().results.size(); i++)
                {
                    inst->GetArrayIdx(i) = *this->executionStack.top().results[i].obj;
                }
                this->executionStack.pop();
                inst->assignable = false;

                this->AddResult(inst, true);
            }
            else if(rootNode->subNodes[idx]->type == NodeType::Expr_NewArray)
            {
                // results contains the next n sizes of arrays
                if(this->ExecutionStackTest())
                {
                    this->CreateExecutionRequest(rootNode->subNodes[idx]->subNodes.size());
                    continue;
                }

                std::string primitiveTypeName = std::get<std::string>(rootNode->subNodes[idx]->data);
                
                std::vector<std::int64_t> sizes(this->executionStack.top().results.size());
                for(size_t i=0; i<this->executionStack.top().results.size(); i++)
                {
                    sizes[i] = *(std::int64_t*)this->executionStack.top().results[i].obj->Get();
                }

                this->CreateNDimMatrix(primitiveTypeName, sizes);
            }
            else if(rootNode->subNodes[idx]->type == NodeType::Expr_ObjAccess)
            {
                ObjectRef& OR = std::get<ObjectRef>(rootNode->subNodes[idx]->data);
                ObjectHolder* obj = this->stateMgr->GetVariable(this->scopeStack.top().scopeID, OR);
                this->AddResult(obj->obj, false);
            }
            else if(rootNode->subNodes[idx]->type == NodeType::Expr_Add)
            {
                if(this->ExecutionStackTest())
                {
                    this->CreateExecutionRequest(2);
                    continue;
                }
                ObjectInst* res = new ObjectInst(*this->executionStack.top().results[0].obj + *this->executionStack.top().results[1].obj);
                res->assignable = false;
                this->executionStack.pop();
                this->AddResult(res, true);
            }
            else if(rootNode->subNodes[idx]->type == NodeType::Expr_Sub)
            {
                if(this->ExecutionStackTest())
                {
                    this->CreateExecutionRequest(2);
                    continue;
                }
                ObjectInst* res = new ObjectInst(*this->executionStack.top().results[0].obj - *this->executionStack.top().results[1].obj);
                res->assignable = false;
                this->executionStack.pop();
                this->AddResult(res, true);
            }
            else if(rootNode->subNodes[idx]->type == NodeType::Expr_Mult)
            {
                if(this->ExecutionStackTest())
                {
                    this->CreateExecutionRequest(2);
                    continue;
                }
                ObjectInst* res = new ObjectInst(*this->executionStack.top().results[0].obj * *this->executionStack.top().results[1].obj);
                res->assignable = false;
                this->executionStack.pop();
                this->AddResult(res, true);
            }
            else if(rootNode->subNodes[idx]->type == NodeType::Expr_Mod)
            {
                if(this->ExecutionStackTest())
                {
                    this->CreateExecutionRequest(2);
                    continue;
                }
                ObjectInst* res = new ObjectInst(*this->executionStack.top().results[0].obj % *this->executionStack.top().results[1].obj);
                res->assignable = false;
                this->executionStack.pop();
                this->AddResult(res, true);
            }
            else if(rootNode->subNodes[idx]->type == NodeType::Expr_Div)
            {
                if(this->ExecutionStackTest())
                {
                    this->CreateExecutionRequest(2);
                    continue;
                }
                ObjectInst* res = new ObjectInst(*this->executionStack.top().results[0].obj / *this->executionStack.top().results[1].obj);
                res->assignable = false;
                this->executionStack.pop();
                this->AddResult(res, true);
            }
            else if(rootNode->subNodes[idx]->type == NodeType::Expr_EqTest)
            {
                if(this->ExecutionStackTest())
                {
                    this->CreateExecutionRequest(2);
                    continue;
                }
                ObjectInst temp = *this->executionStack.top().results[0].obj == *this->executionStack.top().results[1].obj;
                ObjectInst* res = new ObjectInst(temp.Cast(this->typeMgr->GetTypeDef(booleanTypeName)));
                res->assignable = false;
                this->executionStack.pop();
                this->AddResult(res, true);
            }
            else if(rootNode->subNodes[idx]->type == NodeType::Expr_NeqTest)
            {
                if(this->ExecutionStackTest())
                {
                    this->CreateExecutionRequest(2);
                    continue;
                }
                ObjectInst temp = *this->executionStack.top().results[0].obj != *this->executionStack.top().results[1].obj;
                ObjectInst* res = new ObjectInst(temp.Cast(this->typeMgr->GetTypeDef(booleanTypeName)));
                res->assignable = false;
                this->executionStack.pop();
                this->AddResult(res, true);
            }
            else if(rootNode->subNodes[idx]->type == NodeType::Expr_GeqTest)
            {
                if(this->ExecutionStackTest())
                {
                    this->CreateExecutionRequest(2);
                    continue;
                }
                ObjectInst temp = *this->executionStack.top().results[0].obj >= *this->executionStack.top().results[1].obj;
                ObjectInst* res = new ObjectInst(temp.Cast(this->typeMgr->GetTypeDef(booleanTypeName)));
                res->assignable = false;
                this->executionStack.pop();
                this->AddResult(res, true);
            }
            else if(rootNode->subNodes[idx]->type == NodeType::Expr_LeqTest)
            {
                if(this->ExecutionStackTest())
                {
                    this->CreateExecutionRequest(2);
                    continue;
                }
                ObjectInst temp = *this->executionStack.top().results[0].obj <= *this->executionStack.top().results[1].obj;
                ObjectInst* res = new ObjectInst(temp.Cast(this->typeMgr->GetTypeDef(booleanTypeName)));
                res->assignable = false;
                this->executionStack.pop();
                this->AddResult(res, true);
            }
            else if(rootNode->subNodes[idx]->type == NodeType::Expr_GtTest)
            {
                if(this->ExecutionStackTest())
                {
                    this->CreateExecutionRequest(2);
                    continue;
                }
                ObjectInst temp = *this->executionStack.top().results[0].obj > *this->executionStack.top().results[1].obj;
                ObjectInst* res = new ObjectInst(temp.Cast(this->typeMgr->GetTypeDef(booleanTypeName)));
                res->assignable = false;
                this->executionStack.pop();
                this->AddResult(res, true);
            }
            else if(rootNode->subNodes[idx]->type == NodeType::Expr_LtTest)
            {
                if(this->ExecutionStackTest())
                {
                    this->CreateExecutionRequest(2);
                    continue;
                }
                ObjectInst temp = *this->executionStack.top().results[0].obj < *this->executionStack.top().results[1].obj;
                ObjectInst* res = new ObjectInst(temp.Cast(this->typeMgr->GetTypeDef(booleanTypeName)));
                res->assignable = false;
                this->executionStack.pop();
                this->AddResult(res, true);
            }
            else if(rootNode->subNodes[idx]->type == NodeType::Expr_Index)
            {
                if(this->ExecutionStackTest())
                {
                    this->CreateExecutionRequest(2);
                    continue;
                }
                ObjectInst* temp = this->executionStack.top().results[0].obj;
                ObjectInst* res = &temp->GetArrayIdx(*(std::int64_t*)this->executionStack.top().results[1].obj->Get());
                res->assignable = true;
                this->executionStack.pop();
                this->AddResult(res, false);
            }
            else if(rootNode->subNodes[idx]->type == NodeType::Expr_Assign)
            {
                if(this->ExecutionStackTest())
                {
                    this->CreateExecutionRequest(2);
                    continue;
                }
                if(this->executionStack.top().results[0].obj->assignable = false) { throw std::runtime_error("Invalid assignment"); }
                *this->executionStack.top().results[0].obj = *this->executionStack.top().results[1].obj;
                this->executionStack.pop();
            }
            else if(rootNode->subNodes[idx]->type == NodeType::Expr_FuncCall)
            {
                Node* thisNode = rootNode->subNodes[idx];
                if(returning)
                {
                    returning = false;
                    this->nodeFrameStack.top().idx++;
                    this->executionStack.pop();
                    this->AddResult(new ObjectInst(*lastReturn), true);
                    continue;
                }

                if(this->ExecutionStackTest())
                {
                    returning = false;
                    this->CreateExecutionRequest(thisNode->subNodes.size());
                    continue;
                }

                FunctionRef FR = std::get<FunctionRef>(thisNode->data);
                Function* calledFunction = this->stateMgr->G_GetFunction(FR.name);
                
                if(calledFunction->signature.parameters.size() != this->executionStack.top().filled)
                {
                    throw std::runtime_error("Invalid Arg count");
                }

                std::int64_t SID = this->stateMgr->CreateScope(FR);
                this->scopeStack.push(Scope{SID, calledFunction});
                this->nodeFrameStack.push(NodeFrame{
                    calledFunction->scopeEAST,
                    0,
                    -1ULL,
                    true,
                    false
                });

                for(size_t i = 0; i < this->executionStack.top().results.size(); i++)
                {
                    VariableSignature VS = calledFunction->signature.parameters[i];
                    ObjectHolder* obj = this->stateMgr->CreateVariable(SID, VS);
                    TypeDef* VSTD = this->typeMgr->GetTypeDef(VS.rawType);
                    if(VS.isArray)
                    {
                        while(VSTD->name != VS.type)
                        try
                        {
                            TypeDef arrType = TypeDef::MakeArray(VSTD);
                            this->typeMgr->AddTypeDef(arrType);
                            VSTD = this->typeMgr->GetTypeDef(arrType.name);
                        }
                        catch(const std::runtime_error& e)
                        {
                            VSTD = this->typeMgr->GetTypeDef(VSTD->name + "[]");
                        }
                        
                    }
                    if(this->executionStack.top().results[i].obj->GetType()->name == VSTD->name)
                    {
                        if(this->executionStack.top().results[i].isTemp)
                        {
                            obj->obj = this->executionStack.top().results[i].obj;
                            this->executionStack.top().results[i].isTemp=false;
                        }
                        else
                        {
                            obj->obj = new ObjectInst(*this->executionStack.top().results[i].obj);
                        }
                    }
                    else
                    {
                        throw std::runtime_error("Argument type mismatch");
                    }
                }

                this->executionStack.pop();
                continue;
            }
            else if(rootNode->subNodes[idx]->type == NodeType::Stmt_Declaration)
            {
                if(this->ExecutionStackTest())
                {
                    this->CreateExecutionRequest(1);
                    continue;
                }
                VariableSignature VS = std::get<VariableSignature>(rootNode->subNodes[idx]->identifier);
                ObjectHolder* obj = this->stateMgr->CreateVariable(this->scopeStack.top().scopeID, VS);

                TypeDef* VSTD = this->typeMgr->GetTypeDef(VS.rawType);
                if(VS.isArray)
                {
                    while(VSTD->name != VS.type)
                    try
                    {
                        TypeDef arrType = TypeDef::MakeArray(VSTD);
                        this->typeMgr->AddTypeDef(arrType);
                        VSTD = this->typeMgr->GetTypeDef(arrType.name);
                    }
                    catch(const std::runtime_error& e)
                    {
                        VSTD = this->typeMgr->GetTypeDef(VSTD->name + "[]");
                    }
                    
                }
                if(this->executionStack.top().results[0].isTemp)
                {
                    if(this->executionStack.top().results[0].obj->GetType()->name == VSTD->name)
                    {
                        obj->obj = this->executionStack.top().results[0].obj;
                        this->executionStack.top().results[0].isTemp=false;
                    }
                    else
                    {
                        throw std::runtime_error("Argument type mismatch");
                    }
                }
                else
                {
                    obj->obj = new ObjectInst(VSTD, VS.flags, VSTD->type == TypeType::Array ? 0 : -1);
                    *obj->obj = *this->executionStack.top().results[0].obj;
                }
                // obj->obj = new ObjectInst(VSTD, VS.flags, VSTD->type == TypeType::Array ? 0 : -1);
                // *obj->obj = *this->executionStack.top().results[0].obj;
                this->executionStack.pop();
            }
            // else if(rootNode->subNodes[idx]->type == NodeType::Stmt_Assignment)
            // {
            //     if(this->ExecutionStackTest())
            //     {
            //         this->CreateExecutionRequest(1);
            //         continue;
            //     }
            //     ObjectRef OR = std::get<ObjectRef>(rootNode->subNodes[idx]->identifier);
            //     ObjectHolder* obj = this->stateMgr->GetVariable(this->scopeStack.top().scopeID, OR);
            //     *obj->obj = *this->executionStack.top().results[0].obj;
            //     this->executionStack.pop();
            // }
            else if(rootNode->subNodes[idx]->type == NodeType::Stmt_If)
            {
                if(this->ExecutionStackTest())
                {
                    this->CreateExecutionRequest(1);
                    continue;
                }
                if(*(bool*)this->executionStack.top().results[0].obj->Get())
                {
                    this->nodeFrameStack.top().idx++;
                    this->nodeFrameStack.push(NodeFrame{
                        rootNode->subNodes[idx],
                        1,
                        -1ULL,
                        false,
                        true
                    });
                    this->executionStack.pop();
                    this->stateMgr->EnterSubscope(this->scopeStack.top().scopeID);
                    continue;
                }
                this->executionStack.pop();
            }
            else if(rootNode->subNodes[idx]->type == NodeType::Stmt_Unless)
            {
                if(this->ExecutionStackTest())
                {
                    this->CreateExecutionRequest(1);
                    continue;
                }
                if(!*(bool*)this->executionStack.top().results[0].obj->Get())
                {
                    this->nodeFrameStack.top().idx++;
                    this->nodeFrameStack.push(NodeFrame{
                        rootNode->subNodes[idx],
                        1,
                        -1ULL,
                        false,
                        true
                    });
                    this->executionStack.pop();
                    this->stateMgr->EnterSubscope(this->scopeStack.top().scopeID);
                    continue;
                }
                this->executionStack.pop();
            }
            else if(rootNode->subNodes[idx]->type == NodeType::Stmt_While)
            {
                if(this->ExecutionStackTest())
                {
                    this->CreateExecutionRequest(1);
                    continue;
                }
                if(*(bool*)this->executionStack.top().results[0].obj->Get())
                {
                    this->nodeFrameStack.push(NodeFrame{
                        rootNode->subNodes[idx],
                        1,
                        -1ULL,
                        false,
                        true
                    });
                    this->executionStack.pop();
                    this->stateMgr->EnterSubscope(this->scopeStack.top().scopeID);
                    continue;
                }
                this->executionStack.pop();
            }
            else if(rootNode->subNodes[idx]->type == NodeType::Stmt_Until)
            {
                if(this->ExecutionStackTest())
                {
                    this->CreateExecutionRequest(1);
                    continue;
                }
                if(!*(bool*)this->executionStack.top().results[0].obj->Get())
                {
                    this->nodeFrameStack.push(NodeFrame{
                        rootNode->subNodes[idx],
                        1,
                        -1ULL,
                        false,
                        true
                    });
                    this->executionStack.pop();
                    this->stateMgr->EnterSubscope(this->scopeStack.top().scopeID);
                    continue;
                }
                this->executionStack.pop();
            }
            else if(rootNode->subNodes[idx]->type == NodeType::Stmt_Return)
            {
                if(this->ExecutionStackTest())
                {
                    this->CreateExecutionRequest(1);
                    continue;
                }
                std::string returnType = this->scopeStack.top().function->signature.type;
                // lastReturn.SetType(this->typeMgr->GetTypeDef(returnType));
                delete lastReturn;
                if(this->executionStack.top().results[0].isTemp)
                {
                    lastReturn = this->executionStack.top().results[0].obj;
                    this->executionStack.top().results[0].isTemp = false;
                }
                else
                {
                    lastReturn = new ObjectInst(*this->executionStack.top().results[0].obj);
                }
                this->ForcePopStacks();
                returning = true;
                continue;
            }
            else
            {
                std::cout<<"Unknown Type: "<< rootNode->subNodes[idx]->type<<std::endl;
                throw std::runtime_error("Interpreter Exception");
            }
            this->nodeFrameStack.top().idx++;
        }

        ObjectInst ret = ObjectInst(*lastReturn);
        delete lastReturn;
        return ret;
    }
}