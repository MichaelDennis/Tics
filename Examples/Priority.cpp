/*
MIT License

Copyright (c) 2026 Michael Dennis McDonnell

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files(the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions :

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/

//-----------------------------------------------------------------------------
// Priority Example
//
// Simple example to show that tasks are added to the ReadyList according to
// their priority when the task is created.
//
// Note that the task itself is not added to they ReadyList. Instead, a msg is
// created whose Receiver field points to the task, and that msg is added to
// the ReadyList.
//
// The ReadyList orders msg priorities from highest to lowest, highest msgs are
// at the front of the list.
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Includes
//-----------------------------------------------------------------------------
#include "Tics.hpp"
#include <iostream>

//-----------------------------------------------------------------------------
/// Namespaces - std
//-----------------------------------------------------------------------------
using namespace std;

//-----------------------------------------------------------------------------
/// Namespaces - TicsNameSpace
//-----------------------------------------------------------------------------
using namespace TicsNameSpace;
//-----------------------------------------------------------------------------
// enums
//-----------------------------------------------------------------------------
enum
{
    // The number of PriorityTaskClass instances to create.
    NumPriorityTasks = 4,
};

//-----------------------------------------------------------------------------
// Define the Priority Task class - you must inherit from TaskClass and
// implement the virtual function "Task".
//-----------------------------------------------------------------------------
class PriorityTaskClass : public TaskClass
{
  public:
    // Functions

    // Constructor
    PriorityTaskClass(const char *name, int priority) : TaskClass(name, priority) {}

    void Task();
};

//-----------------------------------------------------------------------------
// Table of PriorityTaskClass instances.
//-----------------------------------------------------------------------------
PriorityTaskClass *PriorityTask[NumPriorityTasks];

//-----------------------------------------------------------------------------
// Implement the Priority Task function.
//-----------------------------------------------------------------------------
void PriorityTaskClass::Task(void)
{
    // Counter initialization.
    int i = 0;

    // The task body is always an infinite loop.

    while (true)
    {
        // The PriorityTaskClass task instance does nothing except that it wakes up each second.
        // This is just a dummy class. The main point of this example is to show you how priorities
        // are managed.
        Pause(1000);
    }
}

//-----------------------------------------------------------------------------
// Create PriorityTasks and start tasking.
//-----------------------------------------------------------------------------
int main()
{
    int j = 0;
    NodeClass *node;
    MsgClass *msg;

    // Print out table header.
    cout << "* PriorityTaskClass Instances With Their Respective Priorities (lowest to highest)*"
         << endl
         << endl;

    // Create the Priority task instances, each 1 priority higher than the last.
    for (int i = 0; i < NumPriorityTasks; i++)
    {
        // Create the next PriorityTaskClass instance at a priority 1 higher than the last.
        PriorityTask[i] = new PriorityTaskClass("PriorityTask", (MediumPriority + i));

        // Print out the priority of the current task's instance.
        cout << "PriorityTask[" << i << "] = " << PriorityTask[i]->Priority << endl;
    }

    // Print out the header for the ReadyList items.
    cout << endl
         << "ReadyList Dump From Head to Tail (i.e., highest priority to lowest)" << endl
         << endl;

    // Print out the priorities of the task instances after they have been added to the ReadyList.
    for (node = ReadyList.Head->Next; node != ReadyList.Tail; node = node->Next)
    {
        // The ReadyList is a list of MsgClass objects.
        msg = (MsgClass *)node;

        // Only print out the PriorityTask[] instances.
        if (msg->Receiver->Name[0] != 'P')
        {
            continue;
        }

        // Print the task name and its priority. Higher priority tasks are closer
        // to the front of the ReadyList. Note that although PriorityTask[0] was
        // created first, it was inserted into the ReadyList according to its priority
        // which put it at the end of the ReadyList.
        cout << msg->Receiver->Name << "[" << NumPriorityTasks - ++j << "]"
             << " Priority = " << msg->Receiver->Priority << endl;
    }

    // Start tasking.
    Suspend();

    // We will never get here.
    return 0;
}
