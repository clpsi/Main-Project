```mermaid
erDiagram
    build_controller_component }|--|{ Camera_Interface : "supports"
    build_base_component }|--|{ Vehicle_Interface : "supports"
    Camera_Interface }|--|{ Build_Camera : "supports"
    Help_Functions }|--|{ build_controller_component : "helps"
    Vehicle_Interface }|--|{ Vehicle : "supports"
    Build_Camera }|--|{ Tools : "spawns"
    Tools ||..o| Vehicle : "changes"
    Tool_Interface }|--|{ Tools : "supports"
    cppFunctions.cpp }|--|{ build_controller_component : "uses"
```
