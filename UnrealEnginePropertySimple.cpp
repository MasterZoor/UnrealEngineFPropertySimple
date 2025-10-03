#include <iostream>
#include <string>
#include <unordered_map>
#include <memory>
#include <vector>
#include <sstream>
#include <type_traits>

class FProperty {
protected:
    std::string Name;
    std::string Meta;

public:
    FProperty(const std::string& InName, const std::string& InMeta = "")
        : Name(InName), Meta(InMeta) {
    }
    virtual ~FProperty() {}

    virtual std::string GetTypeName() const = 0;
    virtual std::string ToString(void* Container) const = 0;
    virtual void SetFromString(void* Container, const std::string& Str) = 0;
    virtual void CopyValue(void* SrcContainer, FProperty* Dest, void* DestContainer) const = 0;

    const std::string& GetName() const { return Name; }
    const std::string& GetMeta() const { return Meta; }
};

namespace Lex {
    inline bool TryParseString(int& Out, const std::string& Str) {
        try { Out = std::stoi(Str); return true; }
        catch (...) { return false; }
    }
    inline bool TryParseString(float& Out, const std::string& Str) {
        try { Out = std::stof(Str); return true; }
        catch (...) { return false; }
    }
    inline bool TryParseString(std::string& Out, const std::string& Str) {
        Out = Str; return true;
    }
}

template<typename T>
class FNumericProperty : public FProperty {
public:
    T* Ptr;

    FNumericProperty(const std::string& InName, T* InPtr, const std::string& InMeta = "")
        : FProperty(InName, InMeta), Ptr(InPtr) {
    }

    virtual std::string ToString(void* Container) const override {
        return std::to_string(*Ptr);
    }

    virtual void SetFromString(void* Container, const std::string& Str) override {
        T Temp{};
        if (Lex::TryParseString(Temp, Str)) {
            *Ptr = Temp;
        }
    }

    virtual void CopyValue(void* SrcContainer, FProperty* Dest, void* DestContainer) const override {
        if (FNumericProperty<int>* DestInt = dynamic_cast<FNumericProperty<int>*>(Dest)) {
            DestInt->SetFromString(DestContainer, std::to_string(*Ptr));
        }
        else if (FNumericProperty<float>* DestFloat = dynamic_cast<FNumericProperty<float>*>(Dest)) {
            DestFloat->SetFromString(DestContainer, std::to_string(*Ptr));
        }
        else if (class FStrProperty* DestStr = dynamic_cast<class FStrProperty*>(Dest)) {
            DestStr->SetFromString(DestContainer, std::to_string(*Ptr));
        }
    }
};

class FIntProperty : public FNumericProperty<int> {
public:
    using FNumericProperty<int>::FNumericProperty;
    virtual std::string GetTypeName() const override { return "int32"; }
};

class FFloatProperty : public FNumericProperty<float> {
public:
    using FNumericProperty<float>::FNumericProperty;
    virtual std::string GetTypeName() const override { return "float"; }
};

class FStrProperty : public FProperty {
public:
    std::string* Ptr;

    FStrProperty(const std::string& InName, std::string* InPtr, const std::string& InMeta = "")
        : FProperty(InName, InMeta), Ptr(InPtr) {
    }

    virtual std::string GetTypeName() const override { return "FString"; }
    virtual std::string ToString(void* Container) const override { return *Ptr; }
    virtual void SetFromString(void* Container, const std::string& Str) override { *Ptr = Str; }

    virtual void CopyValue(void* SrcContainer, FProperty* Dest, void* DestContainer) const override {
        if (FIntProperty* DestInt = dynamic_cast<FIntProperty*>(Dest)) {
            int Temp{};
            if (Lex::TryParseString(Temp, *Ptr))
                DestInt->SetFromString(DestContainer, std::to_string(Temp));
        }
        else if (FFloatProperty* DestFloat = dynamic_cast<FFloatProperty*>(Dest)) {
            float Temp{};
            if (Lex::TryParseString(Temp, *Ptr))
                DestFloat->SetFromString(DestContainer, std::to_string(Temp));
        }
        else if (FStrProperty* DestStr = dynamic_cast<FStrProperty*>(Dest)) {
            DestStr->SetFromString(DestContainer, *Ptr);
        }
    }
};

template<typename T>
class FArrayProperty : public FProperty {
public:
    std::vector<T>* Ptr;

    FArrayProperty(const std::string& InName, std::vector<T>* InPtr, const std::string& InMeta = "")
        : FProperty(InName, InMeta), Ptr(InPtr) {
    }

    virtual std::string GetTypeName() const override { return "TArray"; }

    virtual std::string ToString(void* Container) const override {
        std::ostringstream ss;
        ss << "[";
        for (size_t i = 0; i < Ptr->size(); ++i) {
            ss << (*Ptr)[i];
            if (i + 1 < Ptr->size()) ss << ", ";
        }
        ss << "]";
        return ss.str();
    }

    virtual void SetFromString(void* Container, const std::string& Str) override {
        // Simple: append if numeric
        T Temp{};
        if (std::is_same<T, int>::value) {
            if (Lex::TryParseString(Temp, Str))
                Ptr->push_back(Temp);
        }
    }

    virtual void CopyValue(void* SrcContainer, FProperty* Dest, void* DestContainer) const override {
        if (FArrayProperty<T>* DestArr = dynamic_cast<FArrayProperty<T>*>(Dest)) {
            *(DestArr->Ptr) = *Ptr;
        }
    }
};

class MyActor;

class FObjectProperty : public FProperty {
public:
    void** Ptr; // generic pointer to avoid circular dependency

    FObjectProperty(const std::string& InName, void** InPtr, const std::string& InMeta = "")
        : FProperty(InName, InMeta), Ptr(InPtr) {
    }

    virtual std::string GetTypeName() const override { return "UObject*"; }

    virtual std::string ToString(void* Container) const override {
        return *Ptr ? "Object(pointer)" : "null";
    }

    virtual void SetFromString(void* Container, const std::string& Str) override {}

    virtual void CopyValue(void* SrcContainer, FProperty* Dest, void* DestContainer) const override {
        if (FObjectProperty* DestObj = dynamic_cast<FObjectProperty*>(Dest)) {
            *(DestObj->Ptr) = *Ptr;
        }
    }
};

// ----------------------
// Forward declaration
// ----------------------
class FClassProperty : public FProperty {
public:
    std::string* ClassNamePtr;   // Name of the class
    void* DefaultObject;         // optional pointer to default instance

    FClassProperty(const std::string& InName, std::string* InClassNamePtr, void* InDefaultObj = nullptr, const std::string& InMeta = "")
        : FProperty(InName, InMeta), ClassNamePtr(InClassNamePtr), DefaultObject(InDefaultObj) {
    }

    virtual std::string GetTypeName() const override { return "UClass*"; }

    virtual std::string ToString(void* Container) const override {
        return &*ClassNamePtr ? *ClassNamePtr : "null";
    }

    virtual void SetFromString(void* Container, const std::string& Str) override {
        *ClassNamePtr = Str;
    }

    virtual void CopyValue(void* SrcContainer, FProperty* Dest, void* DestContainer) const override {
        if (FClassProperty* DestClass = dynamic_cast<FClassProperty*>(Dest)) {
            *(DestClass->ClassNamePtr) = *ClassNamePtr;
            DestClass->DefaultObject = DefaultObject; // copy default pointer too
        }
    }
};
class MyActor {
public:
    int Health = 100;
    float Speed = 420.f;
    std::string Name = "Hero";
    std::vector<int> Inventory{ 1,2,3 };
    MyActor* Target = nullptr;

    std::string ClassName = "MyActor";   // for FClassProperty
    void* DefaultInstance = nullptr;     // optional template object

    std::unordered_map<std::string, std::unique_ptr<FProperty>> Properties;

    MyActor() {
        Properties["Health"] = std::make_unique<FIntProperty>("Health", &Health, "Player HP");
        Properties["Speed"] = std::make_unique<FFloatProperty>("Speed", &Speed, "Movement Speed");
        Properties["Name"] = std::make_unique<FStrProperty>("Name", &Name, "Actor Name");
        Properties["Inventory"] = std::make_unique<FArrayProperty<int>>("Inventory", &Inventory, "Bag items");
        Properties["Target"] = std::make_unique<FObjectProperty>("Target", (void**)&Target, "Target object");
        Properties["Class"] = std::make_unique<FClassProperty>("Class", &ClassName, DefaultInstance, "Actor Class");
    }
};



int main() {
    MyActor Actor1, Actor2;

    std::cout << "=== Initial ===\n";
    for (auto& pair : Actor1.Properties) {
        std::string N = pair.first;
        FProperty* P = pair.second.get();
        std::cout << N << " = " << P->ToString(&Actor1) << "\n";
    }

    std::cout << "\n=== Copy Health -> Speed ===\n";
    Actor1.Properties["Health"]->CopyValue(&Actor1, Actor2.Properties["Speed"].get(), &Actor2);
    std::cout << "Actor2.Speed = " << Actor2.Properties["Speed"]->ToString(&Actor2) << "\n";

    std::cout << "\n=== Copy Speed -> Name ===\n";
    Actor2.Properties["Speed"]->CopyValue(&Actor2, Actor2.Properties["Name"].get(), &Actor2);
    std::cout << "Actor2.Name = " << Actor2.Properties["Name"]->ToString(&Actor2) << "\n";

    std::cout << "\n=== Copy Inventory ===\n";
    Actor1.Inventory.push_back(42);
    Actor1.Properties["Inventory"]->CopyValue(&Actor1, Actor2.Properties["Inventory"].get(), &Actor2);
    std::cout << "Actor2.Inventory = " << Actor2.Properties["Inventory"]->ToString(&Actor2) << "\n";

    std::cout << "\n=== Object reference ===\n";
    Actor1.Target = &Actor2;
    std::cout << "Actor1.Target = " << Actor1.Properties["Target"]->ToString(&Actor1) << "\n";
    std::cout << "Actor2.Target = " << Actor2.Properties["Target"]->ToString(&Actor2) << "\n";

    Actor1.Properties["Target"]->CopyValue(&Actor1, Actor2.Properties["Target"].get(), &Actor2);
    std::cout << "Actor2.Target = " << Actor2.Properties["Target"]->ToString(&Actor2) << "\n";

    // Print initial class property
    std::cout << "Actor1.Class = " << Actor1.Properties["Class"]->ToString(&Actor1) << "\n";

    // Change class
    Actor1.Properties["Class"]->SetFromString(&Actor1, "SuperActor");
    std::cout << "Actor1.Class (after change) = " << Actor1.Properties["Class"]->ToString(&Actor1) << "\n";

    // Copy class property to another actor
    Actor1.Properties["Class"]->CopyValue(&Actor1, Actor2.Properties["Class"].get(), &Actor2);
    std::cout << "Actor2.Class (after copy) = " << Actor2.Properties["Class"]->ToString(&Actor2) << "\n";

    return 0;
}
