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
//
// Copyright (c) 2026, Tics Realtime (Michael McDonnell)
//
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Includes
//-----------------------------------------------------------------------------
#include "Tics.hpp"
#include <stdint.h>

//-----------------------------------------------------------------------------
// Globals, externs, and statics.
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
// Start TicsNameSpace
//-----------------------------------------------------------------------------

namespace TicsNameSpace
{
// Initialize the static Tics base class Id counter. All Tics class
// ultimately inherit from TicsBaseClass.
int TicsBaseClass::IdCounter = 0;

// Whenever we switch to a new task, we increment the session number.
// Used for error checking.
int TicsBaseClass::SessionNum = 0;

// Msgs are created by allocating a memory block from this area.
// An instance of MemMgrClass class is created to manage this space.
// (See the definition of MemMgr below).
int MemMgrSpace[SizeMemMgr / sizeof(int)];

// Create an instance of MemMgrClass to allow for allocation and
// deallocation of memory blocks using the space provided by
// MemMgrSpace (defined above). You can think of the MemMgrClass
// as being similar to malloc(), with member functions to allocate and
// deallocate memory. A chunk of memory needs to be provided to the
// MemMgrClass constructor, from which blocks of memory are carved
// out when needed. See MemMgrSpace[] above.
MemMgrClass MemMgr(MemMgrSpace, SizeMemMgr);

// Various flags used by Tics. Setting SafeModeFlag which performs extra checks.
FlagsClass TicsFlags(SafeModeFlag);

// List of tasks waiting to run. Actually it's a list of msgs which include a pointer to
// the task that the msg is destined for which is the task that will run when the msg
// bubbles up to the front of the list.
MsgListClass ReadyList;

// List of tasks that currently exist in the system.
TaskListClass TaskList;

// List of msgs that will be sent out after so many clock ticks.
// A task is put to sleep (see Pause() or StartTimer()) by the task
// sending itself a delayed msg, then waiting for the msg, which
// suspends the task until a msg is sent to it.
DelayListClass DelayList;

// List of msgs that are marked for deletion. Msgs are valid while in the task that
// was waiting for the msg. Once the task relinquishes control, after removing the msg
// from the msg queue, the msg is added to the DeleteList. Then, at the next context switch,
// Tic deletes every msg in the DeleteList.
ListClass DeleteList;

// List of user reset functions.
ListClass UserResetList;

// Pointer to the task that will be running after a context switch. CurrentTask is
// set to NextTask immediately after the context switch.
TaskClass *NextTask = 0;

// Isr's and external CPUs schedule tasks to run by adding them to this fifo.
FifoClass InterfaceFifo((int)sizeof(TaskClass *), NumInterfaceFifoSlots);

// All errors are handled by calling ErrorHandler.Report().
ErrorHandlerClass ErrorHandler;

// Acts as the CurrentTask at startup, since there is no real running task at startup.
DummyTaskClass DummyTask("DummyTask");

// The first running task. Performs target hardware initializations.
StartupTaskClass StartupTask("StartupTask");

// Pointer to the task that is currently running. Initially we point it to a dummy task.
TaskClass *CurrentTask = &DummyTask;

// A task that Tics maintains for its own use.
TicsSystemTaskClass TicsSystemTask("TicsSystemTask");

// This task runs when no other tasks are ready to run (it's priority is lower than any user or
// system task).
IdleTaskClass IdleTask("IdleTask");

//-----------------------------------------------------------------------------
/// \brief StackClass constructor. Allocates stack space and defines the stack
/// protective pad.
///
/// Allocate memory for the stack memory pool, and define the protective "pad"
/// area at the bottom of the stack, which is used to detect pending stack overflow.
/// All task stack memory is allocated from this pool.
///
/// \param stackSizeInBytes - The total number of bytes to reserve for the
/// stack memory pool.
///
/// \param stackPadSizeInBytes - The pad is an area at the bottom of stack memory.
/// Any writes to this area will generate an error.
///
/// Note: This function may reduce the stack size to a smaller value.
//-----------------------------------------------------------------------------
StackClass::StackClass(int stackSizeInBytes, int stackPadSizeInBytes)
{
    // Check the stack size.
    if (StackSizeIsValid(stackSizeInBytes) == false)
    {
        ErrorHandler.Report(ErrorInvalidStackSize);
    }

    // SavedSp is used to save the SP of the task being switched out.
    SavedSp = 0;

    // Since the default stack size may be changed by the user, we check it here.
    if (DefaultStackSizeInBytes > MaxStackSizeInBytes ||
        DefaultStackSizeInBytes < MinStackSizeInBytes)
    {
        ErrorHandler.Report(ErrorDefaultStackSizeOutOfRange);
    }

    // Check the stack size parameter and generate an error if it is out of range.
    if (stackSizeInBytes > MaxStackSizeInBytes || stackSizeInBytes < MinStackSizeInBytes)
    {
        ErrorHandler.Report(ErrorInvalidStackSize);
    }

    // Get the StackSizeInBytes based on a stack composed of multiples of sizeof(StackType).
    // For example, a stackSizeInBytes arg of 9 bytes would result in a StackSizeInBytes
    // value of 8 bytes.
    StackSizeInBytes = (stackSizeInBytes / (int)sizeof(StackType)) * (int)sizeof(StackType);

    // Set the pad size. The pad is a low water mark at the bottom of the stack.
    StackPadSizeInBytes = stackPadSizeInBytes;

    // Allocate stack memory.
    StackBottom = (StackType *)MemMgr.Allocate(StackSizeInBytes);

    // Compute stack top pointer. (The SP is decremented first, bringing it
    // to the top of the stack, so no need to subtract 1 in the equation below.)
    StackTop = StackBottom + (StackSizeInBytes / sizeof(StackType));

    // Force the StackTop to a 16 byte boundary to conform to ABI rules and
    // recompute StackSizeInBytes.
    AdjustStackTopAndStackSize();

    // Fill the entire stack area with a pattern. Used as a way to detect stack overflow.
    MemSet(StackBottom, StackSizeInBytes, DefaultStackPadBytePattern);
}

//-----------------------------------------------------------------------------
/// \brief Adjust StackTop to a 16 byte boundary to conform to ABI rules.
///
/// The member variable StackTop is adjusted to meet ABI requirements.
//-----------------------------------------------------------------------------
void StackClass::AdjustStackTopAndStackSize()
{
    // Use uintptr_t to protect pointer width sizes during cross-compilation.
    // This scales automatically to 4 bytes on embedded targets and 8 bytes on x86_64.
    uintptr_t rawStackTop = (uintptr_t)StackTop;

    // Mask out the lower 4 bits to force a strict 16-byte boundary alignment.
    rawStackTop &= (uintptr_t)SixteenByteBoundaryMask;

    // Save the corrected aligned address safely back into the stack top variable.
    StackTop = (StackType *)rawStackTop;

    // Compute the new StackSizeInBytes down to the individual byte.
    // Cast explicitly to int to match your class's member definitions.
    StackSizeInBytes = (int)((StackTop - StackBottom) * sizeof(StackType));
}

//-----------------------------------------------------------------------------
/// \brief StackClass destructor. Deallocates stack memory.
//-----------------------------------------------------------------------------
StackClass::~StackClass(void)
{
    // Put the stack memory back on the proper free list.
    MemMgr.DeAllocate(StackBottom);
}

//-----------------------------------------------------------------------------
/// \brief Make various checks to ensure that the stack has not been corrupted.
//-----------------------------------------------------------------------------
void StackClass::Check(void)
{
    StackType *currentSp = 0;
    int stackPadSizeInWords = (StackPadSizeInBytes / (int)sizeof(StackType));
    int unusedStackSizeInBytes;

    // Return if safe mode is off.
    if (SafeModeIsOff())
    {
        return;
    }

    // Read the current CPU stack pointer.
    currentSp = (StackType *)GetTaskStackPointer();

    // Convert to an integer.
    uintptr_t currentSpValue = (uintptr_t)currentSp;

    // Convert to an integer.
    uintptr_t StackBottomValue = (uintptr_t)StackBottom;

    // Convert to an integer.
    uintptr_t StackTopValue = (uintptr_t)StackTop;

    // The DummyTask is the first task to check, but since the
    // sp when the CurrentTask is the DummyTask is actually the
    // system task sp used in main(), so we skip the stack checks
    // i that case.
    if (CurrentTask != &DummyTask)
    {
        // Check if the sp has moved below the bottom of the stack.
        if (currentSpValue < StackBottomValue)
        {
            ErrorHandler.Report(ErrorCurrentSpIsBelowStackBottom);
        }

        // Check if the sp is above the top of the stack.
        // Note: Initially the sp is set to StackTop + 1, which is a valid value
        // because the first valid stack operation will be a push, which means the
        // the first value written to the stack will be written to StackTop.
        else if (currentSpValue > (StackTopValue + 1))
        {
            ErrorHandler.Report(ErrorCurrentSpIsAboveStackTop);
        }

        // Compute the size of the unused stack area.
        unusedStackSizeInBytes = (currentSp - StackBottom) * (int)sizeof(StackType);

        // Check to see if the stack pointer is in the pad area.
        if (unusedStackSizeInBytes < StackPadSizeInBytes)
        {
            StackType *ptr = StackBottom;
            ErrorHandler.Report(ErrorStackOverFlow);
        }
    }

    // If the forbidden stack area has been written to, then report an error.
    // In the rare case where sizeof(StackType) is > sizeof(int),the extra bytes
    // will not be filled nor will they be checked.
    for (int i = 0; i < stackPadSizeInWords; i++)
    {
        if (StackBottom[i] != DefaultStackPadWordPattern)
        {
            ErrorHandler.Report(ErrorStackPadAreaWasWrittenTo);
        }
    }
}

//--------------------TaskClass Member Functions-------------------

//-----------------------------------------------------------------------------
/// \brief Adds a TaskClass instance to the TaskList.
//-----------------------------------------------------------------------------
void TaskListClass::Add(TaskClass *task)
{
    // Add the node to the list.
    ListClass::Add((NodeClass *)task);
}

//-----------------------------------------------------------------------------
/// \brief Perform a context switch.
//-----------------------------------------------------------------------------
void TaskClass::Suspend(void)
{
    MsgClass *msg;

    // Delete msgs that have already been processed by tasks.
    if (DeleteList.IsNotEmpty())
    {
        DeleteList.Flush();
    }

    // Check for timeouts and external msgs (e.g., from an isr or external processor).
    CheckForSystemEvents();

    // If there are msgs in the Ready List, then process the next msg.
    if (ReadyList.IsNotEmpty())
    {
        // Get the next Ready List msg.
        msg = (MsgClass *)ReadyList.Remove();

        // Get the next task to run.
        NextTask = msg->Receiver;

        // Check the next task for validity;

        // Make sure that the receiver task is a non-null pointer.
        if (NextTask == 0)
        {
            ErrorHandler.Report(ErrorTheNextTaskToRunPtrIsNull);
        }

        // Make sure the receiver task exists.
        if (NextTask->TaskExists() == false)
        {
            ErrorHandler.Report(ErrorTheNextTaskToRunDoesNotExist);
        }

        // Make sure that the receiver task was not deleted and returned to the free list or
        // recycled.
        if (msg->ReceiverId != NextTask->Id)
        {
            ErrorHandler.Report(ErrorTaskIdMismatchCorruptedMsg);
        }

        // A ScheduleMsg is just a wakeup msg; it has no data or meaning to the task,
        // so there is no need to add the msg to the task's msg list. (We will still
        // switch to the new task, we just don't put the ScheduleMsg in its msg list.)
        if (msg->MsgNum == ScheduleMsg)
        {
            // Delete the ScheduleMsg, since it will not be put into the task's msg list.
            delete msg;
        }
        else
        {
            // Add the msg to the task's msg list.
            NextTask->MsgList.AddByPriority(msg);
        }
    }
    else
    {
        // Otherwise, if the ReadyList is empty, then run the IdleTask.
        NextTask = &IdleTask;
    }

    // If the next task is the current task, then no need to do a context switch, just return.
    if (CurrentTask == NextTask)
    {
        // Return and continue where the current task left off.
        return;
    }

    // Switch to NextTask.
    TaskSwitch((void **)&Stack.SavedSp, NextTask->Stack.SavedSp);

    // Check the outgoing task's stack.
    Stack.Check();

    // We are now on the NextTask's stack. So, update the CurrentTask.
    UpdateCurrentTask(NextTask);

    // Check the incoming task's stack.
    CurrentTask->Stack.Check();

    // Now we will return to the new task (CurrentTask).
}

//-----------------------------------------------------------------------------
/// \brief Checks for the existence of a task object in the TaskList.
///
/// A convenience function added to TaskClass. It checks the Task List
/// for the existence of a task with the indicated task id.
///
/// \param taskId - The task id to match.
///
/// \return true if the task with Id == taskId exists in the list, false otherwise.
//-----------------------------------------------------------------------------
bool TaskClass::TaskExists(int taskId) { return TaskList.TaskExists(taskId); }

//-----------------------------------------------------------------------------
/// \brief For this list, delete all msgs whose Receiver or Sender task matches
/// the indicated task.
////
/// This function is called on every active task's MsgList as part of a cleanup
/// procedure done prior to deleting a task. We don't want any tasks to have
/// references to the task pending deletion.
///
/// \param task - See the description above.
//-----------------------------------------------------------------------------
bool MsgListClass::RemoveTaskReferences(TaskClass *task)
{
    NodeClass *nextNode;
    MsgClass *msg;
    TaskClass *receiverTask;
    TaskClass *senderTask;
    bool nodeFound = false;

    for (NodeClass *node = Head->Next; node != Tail; node = nextNode)
    {
        // Save the next node, because we may delete the current node and lose the next pointer.
        nextNode = node->Next;

        // Convert to a msg object.
        msg = (MsgClass *)node;

        // Get the Receiver TaskClass object.
        receiverTask = msg->Receiver;

        // Get the Sender TaskClass object.
        senderTask = msg->Sender;

        // If we have a match, remove and delete the msg.
        if (receiverTask == task || senderTask == task)
        {
            Remove(msg);
            delete msg;
            nodeFound = true;
        }
    }

    return nodeFound;
}

//-----------------------------------------------------------------------------
/// \brief Remove and delete zero or more occurrences of a pointer to a
/// a node from this list.
///
/// \param nodeToDelete - A pointer to the node to remove from the list.
//-----------------------------------------------------------------------------
bool ListClass::Delete(NodeClass *nodeToDelete)
{
    NodeClass *node;
    NodeClass *next;
    bool nodeWasDeleted = false;

    if (nodeToDelete == 0)
    {
        ErrorHandler.Report(ErrorAttemptToDeleteANullNode);
    }

    for (node = Head->Next; node != Tail; node = next)
    {
        // We need to save this because tempNode may be deleted in the if test below.
        next = node->Next;

        // If the node matches, then delete it.
        if (node == nodeToDelete)
        {
            Remove(node);
            delete node;
            nodeWasDeleted = true;
        }
    }

    return nodeWasDeleted;
}

//-----------------------------------------------------------------------------
/// \brief Remove and delete all occurrences of a node from a list based on the
/// node Id.
///
/// \param node - The id of the node to remove from the list.
//-----------------------------------------------------------------------------
bool ListClass::Delete(int id)
{
    NodeClass *node;
    NodeClass *next;
    bool nodeWasDeleted = false;

    for (node = Head->Next; node != Tail; node = next)
    {
        // We need to save this because the node may be deleted in the if test below.
        next = node->Next;

        // If it matches, then delete the node.
        if (node->Id == id)
        {
            Remove(node);
            delete node;
            nodeWasDeleted = true;
        }
    }

    return nodeWasDeleted;
}

//-----------------------------------------------------------------------------
/// \brief Insert a msg into a list. Inserts msg a after msg b.
///
/// \param a - Node to insert after msg b.
///
/// \param b - Node after which msg a is inserted.
//-----------------------------------------------------------------------------
void ListClass::Insert(NodeClass *a, NodeClass *b)
{
    // Check to see if we're at the maximum allowed number of msgs.
    if (IsFull())
    {
        ErrorHandler.Report(ErrorListIsFullCannotInsert);
    }

    // Check for any issues before inserting the node a after b.
    DoInsertSafetyChecks(a, b);

    // Insert the msg.
    a->Next = b->Next;
    a->Prev = b;
    b->Next->Prev = a;
    b->Next = a;

    // Mark the node as being in this list.
    a->SetAsInAList(Id);

    // Bump the list content count.
    NumNodesInList++;
}

//-----------------------------------------------------------------------------
/// \brief Unlink (remove) a node from this list, but don't delete it.
///
/// \param a - A pointer to the node to unlink.
///
/// \return A pointer to the unlinked node.
//-----------------------------------------------------------------------------
NodeClass *ListClass::Unlink(NodeClass *a)
{
    // Unlink the msg.
    a->Prev->Next = a->Next;
    a->Next->Prev = a->Prev;

    // Mark the node as not being in a list.
    a->SetAsNotInAList();

    // Zero the removed node links.
    a->Next = a->Prev = 0;

    // Since the node is no longer in the list, decrement the number of nodes in the list.
    NumNodesInList--;

    // Return a pointer to the unlinked node.
    return a;
}

//-----------------------------------------------------------------------------
/// \brief Add a node to the list according to its priority.
///
/// Search starting at the end of the list, since we'll probably add at the
/// end, because all nodes are typically at the same priority.
///
/// \param a - The node to add.
//-----------------------------------------------------------------------------
void ListClass::AddByPriority(NodeClass *a)
{
    NodeClass *b;
    int aPriority;
    int bPriority;

    // Check for list integrity.
    CheckListIntegrity();

    // Get the priority. of the node to add.
    aPriority = a->Priority;

    // First, check for a high priority msg.
    if (aPriority > Head->Next->Priority)
    {
        // Insert node a at the front of the list (after the Head).
        Insert(a, Head);

        // No need to traverse the list, so return.
        return;
    }

    // Scan the list by priority in reverse order, and insert accordingly. We scan in
    // reverse order because most of the time we'll be adding to the end of the list,
    // since typically, msgs wil be sent at the default priority (MediumPriority).
    for (b = Tail->Prev; b != Head; b = b->Prev)
    {
        bPriority = b->Priority;

        if (bPriority >= aPriority)
        {
            // Insert node a after node b.
            Insert(a, b);
            return;
        }
    }

    // If we've fallen to here, the list is either empty, or the node priority is higher than
    // any node in the list. In either case, we want to add the node after the head.
    Insert(a, Head);
}

//-----------------------------------------------------------------------------
/// \brief Add a node to the end of the list.
///
/// \param a - The node to add to the end of the list.
//-----------------------------------------------------------------------------
void ListClass::Add(NodeClass *a)
{
    // Insert the node after the last item in the list (which means in front
    // of the tail).
    Insert(a, Tail->Prev);
}

//-----------------------------------------------------------------------------
/// \brief Add a msg to the Delay List.
///
/// The Delay List is a list whose msgs will be sent out after their respective timers
///  expire. The Delay List is sorted by the msg EndTime field. Smaller EndTime's are
/// at the front of the list.
///
/// \param a - The msg to add to the Delay List.
//-----------------------------------------------------------------------------
void DelayListClass::AddByDelay(MsgClass *a)
{
    MsgClass *b;
    NodeClass *node;

    // Scan the DelayList for timed out msgs.
    for (node = Head->Next; node != Tail; node = node->Next)
    {
        // Convert to a msg.
        b = (MsgClass *)node;

        // Insert msg a in front of msg b if msg a has an earlier end time.
        if (a->EndTime < b->EndTime)
        {
            // Msg a's EndTime is sooner than msg b, so insert it in front
            // of msg b.
            Insert(a, b->Prev);
            return;
        }
    }

    // If we've fallen to here, then the delay time for msg a is larger
    // than any of the msgs in the list, or the list was empty, so
    // in either case, we add it to the end of the list, i.e., in front
    // of the Tail i.e., after Tail->Prev. Note that Tail->Prev points
    // to the Head if the list is empty.
    Insert(a, Tail->Prev);
}

//-----------------------------------------------------------------------------
/// \brief Check for delayed msgs that are ready to be sent.
///
/// Delayed msgs are msgs that will be sent out at a later time, designated by
/// the msg EndTime field. The EndTime field is in units of system ticks (see
/// the function ReadTickCount()). Delayed msgs are held in the DelayList.
/// This function scans the DelayList, and sends out any msg whose EndTime
/// is at or past the current time. Since the DelayList is sorted, smaller
/// delays first, the entire list does not have to be scanned, because if
/// a given msg EndTime is greater than the current time, then all the msgs
/// further down in the list (i.e. those with the same or greater end time) are
/// not timed out either, meaning we exit the search in that situation.
//-----------------------------------------------------------------------------
void DelayListClass::CheckForTimeouts()
{
    NodeClass *node;
    NodeClass *nextNode;
    MsgClass *msg;
    MsgClass *nextMsg;
    TimerTickType currentTime;
    int dtCurrent;

    // If the list is empty, we have no timers to process.
    if (IsEmpty())
    {
        return;
    }

    // Read the current clock tick count.
    currentTime = ReadTickCount();

    // If there is no time change, there is no need to check for expired timers.
    if (LastTime == currentTime)
    {
        return;
    }

    // Look through the delayed msg list for delayed msgs that are ready to be sent.
    for (node = Head->Next; node != Tail; node = nextNode)
    {
        // If the msg is timed out, it will be removed from the list, and added to
        // the ReadyList (see below). Once removed, msg->Next will not point
        // to the next msg in the list. So, we need to save the next msg in
        // the list so that the for-loop works properly.
        nextNode = node->Next;

        // Get the msg.
        msg = (MsgClass *)node;

        // Get the next msg.
        nextMsg = (MsgClass *)nextNode;

        // Get the signed difference between the current tick count and
        // timeout tick count for this msg. This handles timer wrap.
        dtCurrent = (int)(currentTime - msg->EndTime);

        // If we're at or past the delayed msg end time, then dispatch it.
        if (dtCurrent >= 0)
        {
            // Remove the delayed msg from the delay list.
            Remove(msg);

            // For testing. Allows the receiving task to see how well the algorithm is doing.
            msg->Data = dtCurrent;

            // Add the delayed msg to the Ready List.
            ReadyList.AddByPriority(msg);
        }
        else
        {
            // Since this timer is not ready, neither will any of the other timers in the
            // list be ready because the list is ordered from low to high timer values, so,
            // we will exit the timer check loop.
            break;
        }
    }

    // Save for the next time we enter this function.
    LastTime = currentTime;
}

//-----------------------------------------------------------------------------
/// \brief Returns true if the list is empty.
///
/// \return True if the list is empty, false otherwise.
//-----------------------------------------------------------------------------
bool ListClass::IsEmpty(void)
{
    // If the msg count is 0, then there are no msgs in the list.
    return NumNodesInList == 0;

    /* Here is a safer alternate:

    bool ListClass::IsEmpty(void)
{
    // Check if the counter and Head/Tail pointers don't agree.
    if ((NumNodesInList == 0) && (Head->Next != Tail) ||
    (NumNodesInList > 0) && (Head->Next == Tail))
    {
        ErrorHandler.Report(ErrorListCounterMismatch);
    }

    // NumNodesInList is assumed valid at this point, so return accordingly.
    if (NumNodesInList == 0) {
        return true;
    }
    else {
        return false;
    }
}

    */
}

//-----------------------------------------------------------------------------
/// \brief Returns true if the list is not empty.
///
/// \return true if the list is not empty, false otherwise.
//-----------------------------------------------------------------------------
bool ListClass::IsNotEmpty(void)
{
    // If the msg count is not 0, then there are msgs in the list.
    return NumNodesInList != 0;

    /*
    Safer alternate

    bool ListClass::IsNotEmpty(void)
{
    return !IsEmpty();
}

    */
}

//-----------------------------------------------------------------------------
/// \brief Returns true if the list is full.
///
/// \return true if the list is full, false otherwise.
//-----------------------------------------------------------------------------
bool ListClass::IsFull(void)
{
    // The maximum number of msgs allowed in the list is MaxNodes.
    return NumNodesInList >= MaxNodes;
}

//-----------------------------------------------------------------------------
/// \brief Remove the indicated node from the list, but don't delete it.
///
/// Removes, but does not delete, the indicated node. If the node argument is
//  not specified, it will assume its default value of 0, in which case the node
//  at the head of the list is returned. If the node is not found, an error is
//  generated.
///
/// \param a - The node to remove. If 0, the node at the head of the list is returned.
///
/// \return The removed node.
//-----------------------------------------------------------------------------
NodeClass *ListClass::Remove(NodeClass *a)
{
    NodeClass *node;

    // If the list is empty, then error.
    if (IsEmpty())
    {
        ErrorHandler.Report(ErrorCannotRemoveANodeFromAnEmptyList);
    }

    // If no argument was specified, it will assume its default value of 0,
    // in which case we return the node at the head of the list.
    if (a == 0)
    {
        // We know that there is a node at Head->Next because we previously checked for an empty
        // list.
        a = Head->Next;
    }

    // Unlink the node from the list.
    node = Unlink(a);

    // Return a pointer to the unlinked node.
    return node;
}

//-----------------------------------------------------------------------------
/// \brief Checks for the existence of a task object in the Task List.
///
/// This function traverses the master TaskList looking for a direct pointer
/// match with the indicated task object.
///
/// \param task - A pointer to the task object to match.
/// \param id - The node id. If non-zero, it is used as a double check. If
/// the id does not match task->Id, then the node has been recycled and
/// therefore it is invalid and a value of false will be returned.
///
/// \return true if the task argument exists and is valid, false otherwise.
//-----------------------------------------------------------------------------
bool TaskListClass::TaskExists(TaskClass *task, int id)
{
    TaskClass *tempTask;

    // Check the task pointer.
    if (task == 0)
    {
        ErrorHandler.Report(ErrorNullTaskPointerInTaskExists);
    }

    // Look for the task in the list.
    for (NodeClass *node = Head->Next; node != Tail; node = node->Next)
    {
        // Convert to a TaskClass object.
        tempTask = (TaskClass *)node;

        // Check to see if the task object exists.
        if (tempTask == task)
        {
            // A pointer match has been found. Now check for an id number match.
            if (id == 0)
            {
                // The id has not been specified, (0 means it is not specified) so ignore it.
                // Match found.
                return true;
            }
            else if (tempTask->Id == id)
            {
                return true;
            }
            else
            {
                return false;
            }
        }
    }

    // No match was found.
    return false;
}

//-----------------------------------------------------------------------------
/// \brief Checks for the existence of a task object in the TaskList based
/// only on its task Id.
///
/// The Task List contains a list of TaskClass objects. Each object is
/// checked for an id match. A value of true is returned if a match is
/// found, otherwise, false is returned.
///
/// \param id - The task id to match.
///
/// \return true if the task with Id == id exists in the list, false otherwise.
//-----------------------------------------------------------------------------
bool TaskListClass::TaskExists(int id)
{
    TaskClass *task;

    // Look for the task in the list.
    for (NodeClass *node = Head->Next; node != Tail; node = node->Next)
    {
        // Convert to a TaskClass object.
        task = (TaskClass *)node;

        if (task->Id == id)
        {
            // Match found.
            return true;
        }
    }

    // No match was found.
    return false;
}

//-----------------------------------------------------------------------------
/// \brief Remove and delete all the items in the list.
//-----------------------------------------------------------------------------
void ListClass::Flush()
{
    NodeClass *node;
    NodeClass *nextNode;

    // Remove and delete each node.
    for (node = Head->Next; node != Tail; node = nextNode)
    {
        nextNode = node->Next;
        Remove(node);
        delete node;
    }
}

//-----------------------------------------------------------------------------
/// \brief ListClass constructor.
///
/// The list is doubly linked, with permanent Head and Tail nodes, which makes
/// for easier coding and understanding. The list is initialized so that Head
/// and Tail point to each other. ActualHead and ActualTail are NodeClass
/// objects, and Head and Tail are pointers to them.
///
/// \param maxNodes - The maximum number of msgs allowed in the list.
//-----------------------------------------------------------------------------
ListClass::ListClass(int maxNodes) : MaxNodes(maxNodes)
{
    // Assign head and tail. These nodes are never removed from the list, they act as markers.
    Head = &ActualHead;
    Tail = &ActualTail;

    // Set Head and Tail as being in a list. This is needed for error checking.
    Head->SetAsInAList(Id);
    Tail->SetAsInAList(Id);

    // Head priority is higher than any msg priority.
    Head->Priority = HeadPriority;

    // Tail priority is lower than any msg priority.
    Tail->Priority = TailPriority;

    // Link head to tail and tail to head.
    Head->Prev = Head->Next = Tail;
    Tail->Prev = Tail->Next = Head;

    // Initialize the number of nodes in the list.
    NumNodesInList = 0;
}

//-----------------------------------------------------------------------------
/// \brief ListClass destructor.
///
/// The list is doubly linked, with permanent Head and Tail nodes, which makes
/// for easier coding and understanding. A list is deleted by first flushing out
/// all the list nodes by calling the Flush() member function, then deleting
/// the list object itself.
//-----------------------------------------------------------------------------
ListClass::~ListClass()
{
    // Delete all the linked list nodes.
    Flush();

    // There is nothing else to do. The delete operator will delete
    // the ListClass object itself.
}

//-----------------------------------------------------------------------------
/// \brief Sends a msg from within an isr to a task.
///
/// The normal TaskClass::Send() function cannot be used from within an isr
/// because the linked list can get corrupted. Instead, a FifoClass
/// object is used. The isr adds data items to the fifo and the task retrieves
/// the objects from the fifo. The isr must use this function to send data
/// to a task, if that is required. The preferred method is for the isr to handle
/// all necessary work, but if work must be deferred to a task, then this function
/// must be used. When the task runs, it retrieves the data from the fifo by
/// using TaskClass::Wait(FifoClass *fifo, void *data). For this to work, the
/// isr must know which fifo and which task to send the msg to, and the task must
/// know to wait for the appropriate fifo msg.
///
/// \param task - The task to send the data to.
/// \param fifo - The task's fifo.
/// \param data - The data (msg) to be copied into the fifo slot.
///
/// Note: There is no need for an arg that specifies the data size, because
/// the fifo know its slot size. However, you must make sure that the size
/// of the data is the exact same size as the slot. This is done by creating
/// a class like IsrDataClass, and specifying a slot size of sizeof(IsrDataClass)
/// when you create the fifo. See Interrupts.cpp in the Examples folder to see
/// how it is done.
//-----------------------------------------------------------------------------
void Send(TaskClass *task, FifoClass *fifo, void *data)
{
    // Add the data block into the task's fifo. Make sure that the data buffer is the
    // exact same size as the slot. See Interrupts.cpp in the Examples folder.
    fifo->Add(data);

    // Calling Schedule(task, true) adds a pointer to the task into the
    // Interface Fifo. Note that there are two fifos, the Data fifo, which contains
    // the msg sent to the handler task, and the Interface Fifo which contains
    // a pointer to the handler task. The Interface Fifo is checked at
    // each context switch, and if a task pointer is found in the Interface Fifo,
    // the task is added to the ReadyList by calling Schedule(task, false) so that
    // the handler task can run and pull the data from the Data Fifo.
    Schedule(task, true);
}

//-----------------------------------------------------------------------------
/// \brief Waits for a fifo msg.
///
/// See the description given above for Send().
///
/// \param fifo - A pointer to the Data Fifo.
/// \param data - A pointer to the data buffer that will receive the fifo data.
//-----------------------------------------------------------------------------
void TaskClass::Wait(FifoClass *fifo, void *data)
{
    while (true)
    {
        if (fifo->IsNotEmpty())
        {
            // Copy the data from the fifo into the data block. Make sure that the
            // data buffer is the exact same size as the slot. See Interrupts.cpp
            // in the Examples folder.
            fifo->Remove(data);

            // Return the fifo data to the caller.
            return;
        }
        else
        {
            // Suspend until the task is scheduled to run.
            Suspend();
        }
    }
}

//-----------------------------------------------------------------------------
/// \brief Remove and delete zero or more occurrences of a task from the TaskList.
///
/// \param task - The task to remove and delete.
//-----------------------------------------------------------------------------
void TaskListClass::RemoveTask(TaskClass *task)
{
    if (task == 0)
    {
        ErrorHandler.Report(ErrorNullTaskPointer);
    }

    // Delete the task object from the task list.
    Delete(task);
}

//-----------------------------------------------------------------------------
/// \brief For each task in the Task List, remove from its msg list all
/// occurrences of the argument "task".
///
/// \param task - The task to remove.
/// \param removeTheTaskItselfAlso - If true, then remove and delete the task from
/// the TaskList also.
//-----------------------------------------------------------------------------
void TaskListClass::RemoveTaskReferences(TaskClass *task, bool removeTheTaskItselfAlso)
{
    NodeClass *node;
    TaskClass *tempTask;

    // For each task in the Task List, remove from its msg list all occurrences of task (the arg
    // to this function).
    for (node = Head->Next; node != Tail; node = node->Next)
    {
        // The node is actually a task object, so make the conversion.
        tempTask = (TaskClass *)node;

        // Remove all occurrences of the task from tempTask's msg list.
        tempTask->MsgList.RemoveTaskReferences(task);
    }

    // Now remove the task itself from the task list if requested.
    if (removeTheTaskItselfAlso)
    {
        Delete(task);
    }
}

//-----------------------------------------------------------------------------
/// \brief Read and return the tick count from the system clock.
///
/// \return The current system tick count reading.
//-----------------------------------------------------------------------------
TimerTickType ReadTickCount() { return GetSystemTickCount(); }

//-----------------------------------------------------------------------------
/// \brief Add the indicated task to the Ready List or the InterruptFifo.
///
/// The Schedule function is for Tics internal use only. At the user level,
/// the only approved way to schedule a task is to send a msg to it.
///
/// If inIsr is true, the task is added to the Interface Fifo, and will be
/// transferred to the Ready List on the next task switch, otherwise, if inIsr
/// is false, the task is added directly to the Ready List.
///
/// Note: Isr's must not re-enable interrupts - ALL interrupts must remain disabled
/// for the duration of the isr.
///
/// \param task - The task to schedule.
///
/// \param inIsr - Set to true if this function is being called from an isr.
//-----------------------------------------------------------------------------
void Schedule(TaskClass *task, bool inIsr)
{
    // Make sure we have a non-null pointer.
    if (task == 0)
    {
        ErrorHandler.Report(ErrorNullTaskPointerInSchedule);
    }

    // If we're in an interrupt service routine...
    if (inIsr)
    {
        // Schedule the task by adding it to the InterfaceFifo, rather
        // than the Ready List to avoid list corruption.
        // All interrupts must remain disabled while within the isr,
        // otherwise the InterfaceFifo can be corrupted.
        // The InterfaceFifo is checked at each context switch.
        InterfaceFifo.Add((void *)&task);
    }
    else
    {
        // Add a msg to the task to the Ready List.
        ReadyList.AddByPriority(new MsgClass(task, ScheduleMsg, 0, 0, task->Priority));
    }
}

//-----------------------------------------------------------------------------
/// \brief If there are any tasks in the Interface Fifo, move them to the
/// Ready List.
///
/// Tasks can't be scheduled directly (by adding to the Ready List) from within
/// an isr (otherwise, list corruption could occur). Instead, tasks are scheduled
/// by adding them to the Interface Fifo, and then later moved to the
/// Ready List. This function is called at each task switch.
//-----------------------------------------------------------------------------
void CheckForInterrupts()
{
    TaskClass *task;

    // If the Interface Fifo is not empty, then remove the task from it, and schedule it.
    while (InterfaceFifo.IsNotEmpty())
    {
        // Get the task from the Interface Fifo.
        InterfaceFifo.Remove((void *)&task);

        // Check for an invalid task.
        if (task == 0)
        {
            ErrorHandler.Report(ErrorNullTaskPtrInCheckForInterrupts);
        }

        // Check to make sure the task exists.
        if (TaskList.TaskExists(task) == false)
        {
            ErrorHandler.Report(ErrorAttemptToScheduleANonexistentTask);
        }

        // Schedule the task.
        Schedule(task);
    }
}

//-----------------------------------------------------------------------------
/// \brief Check for interrupt msgs and msg timeouts. For Tics system use only.
//-----------------------------------------------------------------------------
void CheckForSystemEvents()
{
    // Check for msgs in the Interface Fifo.
    CheckForInterrupts();

    // Check for expired timers.
    DelayList.CheckForTimeouts();
}

//-----------------------------------------------------------------------------
/// \brief Start tasks running.
///
/// Call this function from main() to start Tics running.
/// Typically you would have created tasks in main() prior
/// to invoking this function.
//-----------------------------------------------------------------------------
void Suspend()
{
    // Suspend the current task, and run the next task in the Ready List.
    // In other words, do a context switch. Only call this function from main().
    // The CurrentTask is DummyTask when Suspend() is invoked from main(). Note also,
    // that the TaskClass has a member function named Suspend() which is different
    // from this version.
    CurrentTask->Suspend();
}

//-----------------------------------------------------------------------------
/// \brief TaskClass constructor. See Tics.hpp for parameter default values.
///
/// \param name - An optional name for the task. The name defaults to 0.
///
/// \param priority - The task priority.
///
/// \param flags - Various flag settings. Flag bits are OR'ed into Flags.
/// The DropUnexpectedMsgsFlag means that if a task is waiting for msgA, and
/// it receives msgB, then msgB is dropped, rather than keeping msgB in
/// the task's msg list. The DoNotScheduleTaskOnCreationFlag means that a ScheduleMsg
/// will not be sent to the task on creation, which means that the task will be put
/// into the ReadyList on creation (this is the default). This forces the task
/// to run at startup time.
///
/// \param stackSizeInBytes - The desired task stack size in bytes. If set equal
/// to 0, a default stack size of DefaultStackSizeInBytes is assigned.
///
/// Note: All the parameters are defaulted. See the definition of the
/// TaskClass constructor in Tics.hpp.
//-----------------------------------------------------------------------------
TaskClass::TaskClass(const char *name, int priority, unsigned int flags, int stackSizeInBytes)
    : Name(name), Priority(priority), Flags(flags), Stack(stackSizeInBytes)
{
    // If the priority is not valid...
    if (!InRange(MinPriority, MaxPriority, priority))
    {
        ErrorHandler.Report(ErrorInvalidPriority);
    }

    // Add the task to the list of active tasks.
    TaskList.Add(this);

    // Prime the stack. Fake out the task's "previous" call to TaskSwitch(). See PrimeStack()
    // for details. Note that the first time "resuming" the task, there is no previous task
    // context that was saved. So we fake it out by pushing data onto the stack.
    Stack.PrimeStack();

    // Schedule this task if we're allowed to do so.
    if (Flags.IsClr(DoNotScheduleTaskOnCreationFlag))
    {
        Schedule(this);
    }
}

//-----------------------------------------------------------------------------
/// \brief TaskClass destructor. Removes all references to this task, then
/// removes the task itself from the task list.
//-----------------------------------------------------------------------------
TaskClass::~TaskClass()
{
    // Make sure the task exists.
    if (TaskExists(this) == false)
    {
        ErrorHandler.Report(ErrorAttemptToDeleteANonExistentTask);
    }

    // Although a task can delete itself, we recommend against it. Have another task
    // delete it or add the task to the DeleteList().
    if (CurrentTask == this)
    {
        ErrorHandler.Report(ErrorAttemptToDeleteTheCurrentTask);
    }

    // You can't delete system tasks - they're an integral part of Tics.
    if (IsASystemTask())
    {
        ErrorHandler.Report(ErrorAttemptToDeleteASystemTask);
    }

    // You can't delete tasks marked as undeletable.
    if (IsAnUndeletableTask())
    {
        ErrorHandler.Report(ErrorAttemptToDeleteAnUndeletableTask);
    }

    // Remove all the msg's from this task's msg list.
    MsgList.Flush();

    // Check TaskList integrity.
    TaskList.CheckListIntegrity();

    // Remove all occurrences of this task from the msg list of all other tasks.
    TaskList.RemoveTaskReferences(this);

    // Remove all occurrences of this task object from the Ready List.
    ReadyList.RemoveTaskReferences(this);

    // Check DelayList integrity.
    DelayList.CheckListIntegrity();

    // Remove all occurrences of this task object from the DelayList.
    DelayList.RemoveTaskReferences(this);

    // Check TaskList integrity.
    TaskList.CheckListIntegrity();

    // We cannot check the InterfaceFifo for any occurrences of this task because
    // the InterfaceFifo is subject to interrupts. And even if interrupts were not an
    // issue, extracting a task from inside a fifo is a messy job. However,
    // the CheckForInterrupts() function removes the task from the InterfaceFifo,
    // and checks to see if it exists, and if it does not exist, then an error
    // is generated. The best approach is to not delete interrupt handler tasks.
    // And to be safe, interrupt handler tasks should be marked as undeletable
    // by setting the the TaskClass Flags bit named UndeletableTaskFlag.
    // InterfaceFifo.RemoveTaskReferences(task);

    //"Remove()" unlinks the task itself from the TaskList, but it does not delete it.
    // The actual "deletion" of the task is done by the delete operator itself,
    // which is the code that called this destructor.
    TaskList.Remove(this);

    // The node Id will be bumped in the TicBaseClass, so no need to bump it here.
    // Bumping (incrementing) the Id marks the node (TaskClass instance) as changed.
}

//-----------------------------------------------------------------------------
/// \brief Send a msg to this task after the indicated number of ticks.
///
/// \param numTicks - The number of ticks to wait before the msg is sent to
/// this task.
/// \param priority - The priority of the msg.
/// \param msgNum - The msg number of the msg.
//-----------------------------------------------------------------------------
MsgClass *TaskClass::StartTimer(int numTicks, int priority, int msgNum)
{
    // Check for an invalid Delay value.
    if (DelayIsCorrect(numTicks) == false)
    {
        ErrorHandler.Report(ErrorBadTimerTickCount);
    }

    // Send a delayed msg to this task.
    return Send(this, msgNum, 0, numTicks, priority);
}

//-----------------------------------------------------------------------------
/// \brief Put the task to sleep for the indicated number of ticks.
///
/// \param numTicks - The number of ticks to sleep.
///
/// \param priority - The priority of the msg.
//-----------------------------------------------------------------------------
MsgClass *TaskClass::Pause(int numTicks, int priority)
{
    // Start a timer for this task.
    StartTimer(numTicks, priority);

    // Wait for the delayed msg.
    return Wait(TimeoutMsg);
}

//-----------------------------------------------------------------------------
/// \brief Remove the msg with msg number msgNum from this task's msg list,
///  and return a pointer to it.
///
/// As the msg list is traversed, each msg that mismatches is removed from the
/// list and deleted if DropUnexpectedMsgs is true, otherwise, the msg remains
/// in the list. If a match is found, no further traversal of the list occurs.
///
/// The msg is available to the current task until it suspends itself
/// (by waiting for a msg, for example) after which it is deleted.
///
/// If the msg number is AnyMsg, then the first msg in the list is returned,
/// assuming that the list is not empty. In other words, AnyMsg means to
/// return any msg, regardless of the msg number. If the msgNum
/// parameter is not specified, then the first msg in the list is returned.
///
/// \param msgNum - The msg number of the msg to remove. Defaults to AnyMsg.
///
/// \return Returns the msg if found, otherwise 0.
//-----------------------------------------------------------------------------
MsgClass *TaskClass::Recv(int msgNum)
{
    NodeClass *nextNode;
    MsgClass *msg;

    // If the list is empty, then return 0.
    if (MsgList.IsEmpty())
    {
        return 0;
    }

    // Traverse the list looking for a msg with the desired msg number.
    for (NodeClass *node = MsgList.Head->Next; node != MsgList.Tail; node = nextNode)
    {
        // Save the next msg for use in the for loop.
        nextNode = node->Next;

        // Convert the node to a msg.
        msg = (MsgClass *)node;

        // See if we have a match to the msg we're waiting for. AnyMsg will match any msg.
        if (msgNum == AnyMsg || msgNum == msg->MsgNum)
        {
            // Remove the found msg from the msg list.
            MsgList.Remove(msg);

            // Record the current SessionNum. Used for error checking.
            msg->OriginalSessionNum = SessionNum;

            // Add the msg to the delete list, which means that the msg will be deleted on the
            // next Suspend() call. It will survive until the task relinquishes control by
            // waiting for a msg, for example.
            DeleteList.Add(msg);

            // Return a pointer to the msg. The msg will be valid until the current task
            // suspends.
            return msg;
        }
        else
        {
            // Drop the unexpected msg if so enabled, otherwise take no action
            // and keep the msg in the MsgList for later processing.
            if (Flags.IsSet(DropUnexpectedMsgsFlag))
            {
                // Remove the unexpected msg from the msg list.
                MsgList.Remove(msg);

                // Mark the msg for deletion.
                DeleteList.Add(msg);
            }
        }
    }

    // The msg was not found, so return NULL.
    return 0;
}

//-----------------------------------------------------------------------------
/// \brief Check each msg number in the array and check if it is in the
/// task's msg list.
///
/// Note: you must have the DropUnexpectedMsgsFlag set to false (the default)
/// otherwise this function will call the error handler.
///
/// \return Return a pointer to the found msg, otherwise, 0.
///
/// Note: this function is experimental; it may be removed.
//-----------------------------------------------------------------------------
MsgClass *TaskClass::Recv(int *msgNumArray, int numMsgs)
{
    int i;
    MsgClass *msg = 0;

    // The DropUnexpectedMsgsFlag is not allowed in this function.
    if (Flags.IsSet(DropUnexpectedMsgsFlag))
    {
        ErrorHandler.Report(ErrorMsgDroppingIsNotAllowedHere1);
    }

    // Check for invalid numMsgs.
    if (numMsgs > MaxAllowedMsgsInRecv)
    {
        ErrorHandler.Report(ErrorMaxAllowedMsgsInRecv);
    }

    for (i = 0; i < numMsgs; i++)
    {
        msg = Recv(msgNumArray[i]);
        if (msg != 0)
        {
            return msg;
        }
    }

    // No msgs were found. Return a null pointer.
    return 0;
}

//-----------------------------------------------------------------------------
/// \brief Wait for a msg with a particular msg number.
///
/// If the msg is found, then remove it from the list, and return a pointer
/// to it, otherwise, suspend and wait to be rescheduled, which will occur
/// when another msg is sent to this task, at which point the task will resume,
/// and check its msg list again to see if the newly arrived msg matches. If
/// the newly arrived msg does not match, the task again suspends. If the msgNum
/// parameter is not specified, then the first msg in the list is returned.
///
/// \param msgNum - The msg number of the msg to wait for.
///
/// \return Returns A pointer to the msg.
//-----------------------------------------------------------------------------
MsgClass *TaskClass::Wait(int msgNum)
{
    MsgClass *msg;

    while (true)
    {
        // Get the msg.
        msg = Recv(msgNum);

        // If we have the msg in this task's msg list, then return it.
        if (msg != 0)
        {
            return msg;
        }
        else
        {
            // The msg was not found, so suspend until we get another msg.
            Suspend();
        }
    }
}

//-----------------------------------------------------------------------------
/// \brief Wait for any of the msgs listed in an array.
///
/// If the msg is found, then remove it from the list, and return a pointer
/// to it, otherwise, suspend and wait to be rescheduled, which will occur
/// when another msg is sent to this task, at which point the task will resume,
/// and check its msg list again to see if the newly arrived msg matches. If
/// the newly arrived msg does not match, the task again suspends. If the msgNum
/// parameter is not specified, then the first msg in the list is returned.
///
/// \param msgNumArray - An array containing a list of msg numbers. If any
/// of these msg numbers is found in the task's msg list, then remove it
/// and return to the caller, otherwise, suspend until one of the msg numbers
/// is found.
///
/// Note: you must have the DropUnexpectedMsgsFlag set to false (the default)
/// otherwise this function will call the error handler.
///
/// \param numMsgs - The number of msgs in msgNumArray.
///
/// \return Returns a pointer to the msg.
///
/// Note: this function is experimental; it may be removed.
//-----------------------------------------------------------------------------
MsgClass *TaskClass::Wait(int *msgNumArray, int numMsgs)
{
    MsgClass *msg;

    // The DropUnexpectedMsgsFlag is not allowed in this function.
    if (Flags.IsSet(DropUnexpectedMsgsFlag))
    {
        ErrorHandler.Report(ErrorMsgDroppingIsNotAllowedHere2);
    }

    while (true)
    {
        // Get the msg.
        msg = Recv(msgNumArray, numMsgs);

        // If we have the msg in this task's msg list, then remove it and return it.
        if (msg != 0)
        {
            return msg;
        }
        else
        {
            // The msg was not found, so suspend until we get another msg.
            Suspend();
        }
    }
}

//-----------------------------------------------------------------------------
/// \brief Cancel a previously sent msg by deleting it.
///
/// Attempt to remove a previously sent msg with the given node Id from the system.
///
/// \param msg - A pointer to the msg to delete.
/// \param id - Optional. Obtainable from the msg returned by Send() (msg->Id).
///
/// \return true if the msg was canceled, otherwise false.
//-----------------------------------------------------------------------------
bool TaskClass::Cancel(MsgClass *msg, int id)
{
    // Check for a null msg pointer.
    if (msg == 0)
    {
        return false;
    }

    // If the receiver task is not in the task list, then return false.
    if (TaskExists(msg->Receiver) == false)
    {
        return false;
    }

    // The receiver task's msg list.
    MsgListClass *msgList = &msg->Receiver->MsgList;

    // If the msg has not been deleted, it should be in one of the following
    // lists. If the msg has not been found in any of these, false is returned.

    // Check the receiver task's msg list.
    if (msgList->Delete(id))
    {
        return true;
    }

    // Check the Delay List.
    else if (DelayList.Delete(id))
    {
        return true;
    }
    // Check the Ready List.
    else if (ReadyList.Delete(id))
    {
        return true;
    }
    // Check the Delete List.
    else if (DeleteList.Delete(id))
    {
        return true;
    }
    else
    {
        return false;
    }
}

//-----------------------------------------------------------------------------
/// \brief Add a task to the Ready List.
///
/// The Schedule function is for Tics internal use only. At the user level,
/// the only approved way to schedule a task is to send it a msg.
///
/// \param task - The task to add to the Ready List. If no parameter is specified,
/// then "this" task is used.
//-----------------------------------------------------------------------------
void TaskClass::Schedule(TaskClass *task)
{
    TaskClass *taskToSchedule;

    // If no parameter was specified in the call, then default to "this" task object.
    if (task == 0)
    {
        taskToSchedule = this;
    }
    else
    {
        taskToSchedule = task;
    }

    // Schedule the task to run. (Without the namespace qualifier we'd have recursion).
    TicsNameSpace::Schedule(taskToSchedule, false);
}

//-----------------------------------------------------------------------------
/// \brief Reschedule this task.
///
/// Schedule this task to run, (i.e., add it to the Ready List according to
/// its priority), then suspend it. The task will run again when it bubbles
/// to the top of the Ready List.
///
/// Note: The ReadyList is a list of msgs, not tasks. Adding a task to the
/// ReadyList is done by creating a msg with the task as msg->Receiver
/// with the msg's priority set to the priority of the task. See the Schedule
/// function for details.
//-----------------------------------------------------------------------------
void TaskClass::Yield()
{
    // Schedule this task to run again (i.e., add it to the Ready List).
    Schedule();

    // Suspend this task (i.e., perform a context switch). Eventually
    // it will run again, since it has been scheduled.
    Suspend();
}

//-----------------------------------------------------------------------------
/// \brief Reply to the sender of a msg.
///
/// This is a convenience function. You can also reply by sending a msg to
/// the sender of the received msg (msg->Sender), which is what this function
/// does.
///
/// Note that most of the parameters are defaulted, so you don't need th
/// specify them all.
///
/// \param receivedMsg - The msg you received.
/// \param msgNum - The msg number to reply with.
/// \param data - The data to reply with.
/// \param delay - The delay to reply with.
/// \param priority - The priority of the reply msg.
/// \param sender - The sender of the reply (used for aliasing). if 0, it
/// defaults to "this".
//-----------------------------------------------------------------------------
void TaskClass::Reply(MsgClass *receivedMsg, int msgNum, int data, int delay, int priority,
                      TaskClass *sender)
{
    // Check for a null pointer.
    if (receivedMsg == 0)
    {
        ErrorHandler.Report(ErrorNullPointerInTaskClassReply);
    }

    // If the session number has changed, then the receivedMsg has already
    // been recycled, and therefore its Sender field is invalid.
    if (receivedMsg->OriginalSessionNum != SessionNum)
    {
        ErrorHandler.Report(ErrorReceivedMsgHasBeenRecycled);
    }
    // Reply by sending a msg to the sender of the received msg.
    Send(receivedMsg->Sender, msgNum, data, delay, priority, sender);
}

//-----------------------------------------------------------------------------
/// \brief Initialize a MsgClass object.
///
/// This function is called from the constructor.
//-----------------------------------------------------------------------------
void MsgClass::Init()
{
    // Check for a null pointer.
    if (Receiver == 0)
    {
        ErrorHandler.Report(ErrorReceiverIsNullInMsgClassInit);
    }

    // Remember the receiver task id. Used for error checking.
    ReceiverId = Receiver->Id;
}

//-----------------------------------------------------------------------------
/// \brief MsgClass constructor. See Tics.hpp for parameter defaults.
///
/// Most of the parameters are defaulted. See Tics.hpp for defaults.
///
/// The delay parameter is typically set to 0, which is the default.
/// Internally, Tics implements the Pause() function by sending a delayed
/// msg to the task itself, then waiting for a Timeout msg.
/// \param receiver - A pointer to the task you're sending the msg to.
/// \param msgNum - The msg number. See Tics.hpp for msg numbering rules.
/// \param data - The msg data, if any, otherwise, set it to 0.
/// \param delay - The number of clock ticks to wait before sending the msg.
/// \param priority - The msg priority. See Tics.hpp for priority numbering rules.
/// \param sender - A pointer to the task that is sending the msg.
//-----------------------------------------------------------------------------
MsgClass::MsgClass(TaskClass *receiver, int msgNum, int data, int delay, int priority,
                   TaskClass *sender)
    : NodeClass(data, priority), ReceiverId(0), MsgNum(msgNum), Delay(delay), EndTime(0),
      Sender(sender), Receiver(receiver)
{
    // Check msg parameters.
    CheckParameters();

    // Remember the receiver task id. Used for error checking.
    ReceiverId = Receiver->Id;
}

//-----------------------------------------------------------------------------
/// \brief MsgClass destructor.
//-----------------------------------------------------------------------------
MsgClass::~MsgClass()
{
    // Check for corruption.
    if (Receiver == 0 || ReceiverId != Receiver->Id)
    {
        ErrorHandler.Report(ErrorAttemptToDeleteACorruptedMsg);
    }
}

//-----------------------------------------------------------------------------
/// \brief Check msg parameters.
//-----------------------------------------------------------------------------
void MsgClass::CheckParameters()
{
    // Return if we are not in Safe Mode.
    if (SafeModeIsOff())
    {
        return;
    }

    // If the Priority is not within a valid range...
    if (!InRange(MinPriority, MaxPriority, Priority))
    {
        ErrorHandler.Report(ErrorMsgPriorityIsOutOfRange);
    }

    // Check if the MsgNum is within a valid range.
    if (InRange(MinMsgNum, MaxMsgNum, MsgNum) == false)
    {
        ErrorHandler.Report(ErrorMsgNumIsOutOfRange);
    }

    // Check for an invalid Delay value.
    if (Delay < 0 || Delay > MaxTimerSize)
    {
        ErrorHandler.Report(ErrorMsgDelayIsOutOfRange);
    }

    // Make sure we have a valid receiver task. MDM call without using system task.
    if (TicsSystemTask.TaskExists(Receiver) == false)
    {
        ErrorHandler.Report(ErrorReceiverTaskPtrIsNull);
    }
}

//-----------------------------------------------------------------------------
/// \brief Send a msg to a task.
///
/// \param receiver - A pointer to the task that is to receive the msg.
/// \param msgNum - The msg number.
/// \param data - Integer data associated with the msg, if any.
/// \param delay - The number of ticks to wait before sending the msg, if any.
/// \param priority - Determines where in the ReadyList and the receiver's msg list the msg is
/// inserted.
/// \param sender - A pointer to the sender of the msg (used for replying).
///
/// \return A pointer to the msg that was sent.
//-----------------------------------------------------------------------------
MsgClass *TaskClass::Send(TaskClass *receiver, int msgNum, int data, int delay, int priority,
                          TaskClass *sender)
{
    MsgClass *msg = 0;

    // Create the msg.
    msg = new MsgClass(receiver, msgNum, data, delay, priority, sender);

    // Send the created msg, and return a pointer to it.
    return Send(msg);
}

//-----------------------------------------------------------------------------
/// \brief Send a msg to a task.
///
/// \param msg - The msg to send.
///
/// \return A pointer to the msg that was sent.
//-----------------------------------------------------------------------------
MsgClass *TaskClass::Send(MsgClass *msg)
{
    TimerTickType currentTime;

    // Make sure that the receiver task exists.
    if (TaskExists(msg->Receiver) == false)
    {
        ErrorHandler.Report(ErrorReceiverTaskDoesNotExist);
    }

    // If the sender is 0, then make the sender this task.
    if (msg->Sender == 0)
    {
        // Make the sender this task.
        msg->Sender = this;
    }

    // If this is not a delayed msg, then schedule the receiver task to run.
    if (msg->Delay == 0)
    {
        ReadyList.AddByPriority(msg);
    }
    else
    {
        // Get the current system tick count;
        currentTime = ReadTickCount();

        // Compute the delay end time.
        msg->EndTime = currentTime + msg->Delay;

        // Add the delayed msg to the delay list. The receiver task will be added to
        // the Ready List when the timer expires.
        DelayList.AddByDelay(msg);
    }

    // Return the msg that was sent or scheduled to run after a delay.
    return msg;
}

//-----------------------------------------------------------------------------
/// \brief Determine if a task exists.
///
/// \param receiver - A pointer to the task to check for existence.
///
/// \return true if the task exists, false otherwise.
//-----------------------------------------------------------------------------
bool TaskClass::TaskExists(TaskClass *task)
{
    // If no parameter was specified, then make the task this task.
    if (task == 0)
    {
        task = this;
    }

    // Return true if the task exists in the Task List.
    return TaskList.TaskExists(task);
}

//-----------------------------------------------------------------------------
/// \brief The DummyTask.
///
/// This task serves as the CurrentTask so that the very first context switch
// will have a CurrentTask to refer to.
//-----------------------------------------------------------------------------
void DummyTaskClass::Task()
{
    while (true)
    {
        // Wait for any msg, then let the garbage collector drop it.
        Wait();
    }
}

//-----------------------------------------------------------------------------
/// \brief The StartupTask ia the first task to run after power-on.
///
/// This task serves as the NextTask so that the very first context switch
// will have a NextTask to refer to.
//-----------------------------------------------------------------------------
void StartupTaskClass::Task()
{
    // Drop unexpected msgs.
    Flags.FlagBits |= DropUnexpectedMsgsFlag;

    // Initialize target hardware.
    TargetInit();

    while (true)
    {
        // Msgs should never be sent to this task, and if they are, they will be dropped.
        Wait(NullMsg);
    }
}

//-----------------------------------------------------------------------------
/// \brief The IdleTask constructor.
///
//-----------------------------------------------------------------------------
IdleTaskClass::IdleTaskClass(const char *name, int priority, int flags)
    : TaskClass(name, priority, flags) {};

void IdleTaskClass::Task()
{
    while (true)
    {
        // Check for timeouts and interrupts.
        CheckForSystemEvents();

        // Check to see if there are any tasks that are ready to run.
        if (ReadyList.IsEmpty() == false)
        {
            // There is work to do, so suspend this task and run the task at the front of
            // the Ready List.
            Suspend();
        }
        else
        {
            // Users can go into low power mode here if desired.
        }
    }
}

//-----------------------------------------------------------------------------
/// \brief The Tics System Task. This is a general purpose task that
/// we may add cmds to in the future.
///
/// We envision that the system task may be useful in the future.
//-----------------------------------------------------------------------------
void TicsSystemTaskClass::Task()
{
    MsgClass *msg;

    while (true)
    {
        // Wait for a request msg.
        msg = Wait();

        // Process the request.
        switch (msg->MsgNum)
        {
            // For now, drop all msgs.
        default:
            // Mark the msg for deletion.
            DeleteList.Add(msg);

            break;
        }
    }
}

//-----------------------------------------------------------------------------
/// \brief Copy a block of memory.
///
/// \param dst - Where to copy to.
/// \param src - Where to copy from.
/// \param numChars - The number of bytes to copy.
//-----------------------------------------------------------------------------
void MemCopy(volatile void *dst, const volatile void *src, int numChars)
{
    // Cast dst and src to volatile char pointers.
    volatile char *d = (volatile char *)(dst);
    const volatile char *s = (const volatile char *)(src);

    // Convert the pointers to unsigned integers for compare checks.
    uintptr_t dValue = (uintptr_t)d;
    uintptr_t sValue = (uintptr_t)s;

    // Check for null pointers.
    if (dst == 0 || src == 0)
    {
        ErrorHandler.Report(ErrorNullPointerInMemCopy);
    }

    // Check for invalid number of chars to be copied.
    if (numChars <= 0)
    {
        ErrorHandler.Report(ErrorInvalidNumCharsInMemCopy);
    }

    // Check for overlap.
    // The copy is only safe if:
    // dst >= src + numChars   OR   src >= dst + numChars
    // We use integer values to avoid being optimized away.
    if (!(dValue >= sValue + numChars || sValue >= dValue + numChars))
    {
        ErrorHandler.Report(ErrorOverlapInMemCopy);
    }

    // Copy loop.
    for (int i = 0; i < numChars; i++)
    {
        // Copy bytes from src to dst, one by one.
        *d++ = *s++;
    }
}

//-----------------------------------------------------------------------------
/// \brief Determine if two null terminated strings match.
///
/// \param a - String a.
/// \param b = String b.
//-----------------------------------------------------------------------------
bool StringCompare(const char *a, const char *b)
{
    // Check for null pointers.
    if (a == 0 || b == 0)
    {
        return false;
    }

    // If either string is empty, then fail.
    if (*a == 0 || *b == 0)
    {
        return false;
    }

    // Compare loop.
    for (int i = 0; i < (MaxNumStringChars - 1); i++)
    {
        // If the characters don't match, then fail.
        if (*a != *b)
        {
            return false;
        }

        // Since we have fallen to here, that means the the above comparison failed,
        // which means that *a and *b are equal to one another. If they are both equal,
        // and both *a and *b equal 0, then we have a match.
        if (*a == 0 && *b == 0)
        {
            return true;
        }

        // Increment the string pointers.
        a++;
        b++;
    }

    // If we've come to here, then the strings don't match or they
    // are longer than the limit allowed.
    return false;
}

//-----------------------------------------------------------------------------
/// \brief Write a block of memory with the indicated byte value.
///
/// \param dst - Where to copy to.
/// \param numChars - The number of bytes to copy.
/// \param data - The byte to copy.
//-----------------------------------------------------------------------------
void MemSet(void *dst, int numChars, char data)
{
    // Convert void * to char *.
    char *d = (char *)dst;

    // Check for null pointer.
    if (dst == 0)
    {
        ErrorHandler.Report(ErrorNullPointerInMemSet);
    }

    // Check for invalid numChars.
    if (numChars <= 0 || numChars > MaxNumMemSetChars)
    {
        ErrorHandler.Report(ErrorInvalidNumCharsInMemSet);
    }

    // Fill the destination with the indicated data value.
    for (int i = 0; i < numChars; i++)
    {
        // Fill the destination array, byte by byte.
        *d++ = data;
    }
}

//-----------------------------------------------------------------------------
/// \brief Fifo class constructor.
///
/// \param slotSizeInBytes - The size of the fifo array element (slot).
/// \param numSlots - The number of slots in the fifo.
//-----------------------------------------------------------------------------
FifoClass::FifoClass(int slotSizeInBytes, int numSlots)
{
    // We must have at least 2 slots. One is wasted, the other holds data.
    if (numSlots < 2 || numSlots > MaxNumFifoSlots)
    {
        ErrorHandler.Report(ErrorMustHaveAtLeastTwoFifoSlots);
    }

    // Check for invalid slot size.
    if (slotSizeInBytes <= 0 || slotSizeInBytes > MaxFifoSlotSizeInBytes)
    {
        ErrorHandler.Report(ErrorInvalidFifoSlotSize);
    }

    // Assign slot size.
    SlotSizeInBytes = slotSizeInBytes;

    // Assign the total number of slots in the fifo, including the unused slot.
    NumSlots = numSlots;

    // The number of bytes in the fifo.
    FifoSizeInBytes = SlotSizeInBytes * NumSlots;

    // Allocate fifo space.
    FifoSpace = MemMgr.Allocate(FifoSizeInBytes);

    // Check for errors.
    if (FifoSpace == 0)
    {
        ErrorHandler.Report(ErrorCannotAllocateFifoMemory);
    }

    // Point to the last fifo byte. Used to determine when to wrap around the fifo pointers.
    LastFifoByte = (char *)FifoSpace + FifoSizeInBytes - 1;

    // Point front and rear pointers to the first item in the fifo.
    Front = Rear = FifoSpace;
}

//-----------------------------------------------------------------------------
/// \brief Fifo class destructor
///
/// Free the allocated fifo space.
//-----------------------------------------------------------------------------
FifoClass::~FifoClass()
{
    // Free the fifo space that was allocated in the constructor.
    MemMgr.DeAllocate(FifoSpace);
}

//-----------------------------------------------------------------------------
/// \brief Increment the parameter to the next fifo slot.
///
/// This function is used by the Add and Remove methods to advance the front
/// and rear pointers to point to the next fifo slot, and wrap around when the
/// current pointer points to the last byte in the fifo.
///
/// \param item -	The pointer, (either Front or Rear) to be incremented.
/// \returns		Returns the incremented pointer with wrap-around applied
///					as necessary.
//-----------------------------------------------------------------------------
void *FifoClass::Bump(void *item)
{
    char *nextItemPtr;

    // Point to the next item.
    nextItemPtr = (char *)item + SlotSizeInBytes;

    // Convert these pointers to integers to avoid being optimized away.
    uintptr_t nextItemPtrValue = (uintptr_t)nextItemPtr;
    uintptr_t LastFifoByteValue = (uintptr_t)LastFifoByte;

    // Check if the next item is beyond the last byte of the fifo.
    if (nextItemPtrValue > LastFifoByteValue)
    {
        // If so, then wrap around.
        return FifoSpace;
    }
    else
    {
        // Otherwise, move to the next item.
        return nextItemPtr;
    }
}

//-----------------------------------------------------------------------------
/// \brief Adds an item to the fifo. If the fifo is full, an error is generated.
///
/// \param item - A pointer to the item to add to the fifo.
//-----------------------------------------------------------------------------
void FifoClass::Add(void *item)
{
    // If the fifo is full, then error.
    if (IsFull())
    {
        ErrorHandler.Report(ErrorAttemptToAddToAFullFifo);
    }

    // Compute the next slot address without publishing Rear yet.
    void *nextRear = Bump(Rear);

    // Copy the item to the new slot first.
    MemCopy(nextRear, item, SlotSizeInBytes);

    // Publish the updated Rear pointer now that the data is safely in place.
    Rear = nextRear;
}

//-----------------------------------------------------------------------------
/// \brief Copies the next fifo item to remove into the parameter.
///
/// \param item - A pointer to where the removed item should be copied.
///
/// \return A pointer to the removed item.
//-----------------------------------------------------------------------------
void *FifoClass::Remove(void *item)
{
    // If there are no items in the fifo, then error.
    if (IsEmpty())
    {
        // No items to remove.
        ErrorHandler.Report(ErrorAttemptToRemoveFromAnEmptyFifo);
    }

    // Compute the next slot address without freeing the slot yet.
    void *nextFront = Bump(Front);

    // Copy the contents of the slot out before advancing Front.
    MemCopy(item, nextFront, SlotSizeInBytes);

    // Advance Front now that the read is completely finished.
    Front = nextFront;

    // Return the item address, which remains unchanged.
    return item;
}

//-----------------------------------------------------------------------------
/// \brief Returns true if the fifo is empty, false otherwise.
//-----------------------------------------------------------------------------
bool FifoClass::IsEmpty()
{
    // If Front == Rear, then there are no items in the fifo.
    return Front == Rear;
}

//-----------------------------------------------------------------------------
/// \brief Returns true if the fifo is not empty, false otherwise.
//-----------------------------------------------------------------------------
bool FifoClass::IsNotEmpty()
{
    // If Front != Rear, then there are one or more items in the fifo.
    return Front != Rear;
}

//-----------------------------------------------------------------------------
/// \brief Returns true if the fifo is full, false otherwise.
//-----------------------------------------------------------------------------
bool FifoClass::IsFull()
{
    // If advancing Rear points it to Front, then the fifo is full.
    return Bump(Rear) == Front;
}

//-----------------------------------------------------------------------------
/// \brief Returns the number of items (occupied slots) in the fifo.
//-----------------------------------------------------------------------------
int FifoClass::NumItems()
{
    // Convert byte pointers to zero-based slot indices.
    uintptr_t FrontIndex = ((uintptr_t)Front - (uintptr_t)FifoSpace) / SlotSizeInBytes;
    uintptr_t RearIndex = ((uintptr_t)Rear - (uintptr_t)FifoSpace) / SlotSizeInBytes;

    // Compute RearIndex - FrontIndex (mod NumSlots).
    return ModularSubtract(RearIndex, FrontIndex, NumSlots);
}

//-----------------------------------------------------------------------------
/// \brief Performs all necessary fifo resets.
//-----------------------------------------------------------------------------
void FifoClass::Reset()
{
    // Reset the front and rear pointers.
    Front = Rear = FifoSpace;
};

//-----------------------------------------------------------------------------
/// \brief All errors vector here.
///
/// The default behavior is to loop indefinitely. The user can modify this
/// as he wishes. However, this function should never return, since most
/// errors are indicators of a catastrophic system failure, and no further
/// processing should occur.
///
/// \param errorNum - The error number reported by the caller.
//-----------------------------------------------------------------------------
void ErrorHandlerClass::Report(int errorNum)
{
    volatile int count = 0;

    // Protect errorNum from optimization.
    SavedErrorNum = errorNum;

    while (true)
    {
        // For use while in the debugger.Set count to 1 to break.
        if (count == 1)
        {
            break;
        }
    }
}

//-----------------------------------------------------------------------------
/// \brief Add a memory node to a list.
///
/// Initially, blocks of memory are carved out of a single memory array as needed.
/// After the block is deleted it is recycled by adding it to the MemNodeList.
/// This function adds a deleted block (MemNodeClass instance) back into the
/// list.
///
/// \param node - The memory node to add.
//-----------------------------------------------------------------------------
void MemNodeListClass::Add(MemNodeClass *node)
{
    // If the list is empty, then assign the head to this node.
    if (IsEmpty())
    {
        Head = node;
        node->Next = 0;
    }
    else
    {
        // Make node the new first node in the list.
        node->Next = Head;

        // Head points to the first node in the list.
        Head = node;
    }

    // Bump the list node count, since we just added a new node.
    NumNodesInList++;
}

//-----------------------------------------------------------------------------
/// \brief Remove a node with the specified block size.
///
/// \param numBytesRequested - The block size of the requested node.
///
/// \return A pointer to the node if found, otherwise, 0.
//-----------------------------------------------------------------------------
MemNodeClass *MemNodeListClass::Remove(int numBytesRequested)
{
    // Node used in the for loop;
    MemNodeClass *node;

    // The current node will become the previous node when we're done.
    MemNodeClass *prevNode = 0;

    // If the list is empty, we can't remove.
    if (IsEmpty())
    {
        return 0;
    }

    // Traverse the list looking for a node the same size as the
    // number of bytes requested and return a pointer to it if found.
    for (node = Head; node != 0; node = node->Next)
    {
        // See if this node can accommodate the number of bytes requested.
        if (node->NumBytesRequested == numBytesRequested)
        {
            // Decrement the number of nodes in the list, since we'll be removing the node.
            NumNodesInList--;

            // If we're at the first node, then point Head to the next node.
            if (prevNode == 0)
            {
                // Since we'll be removing the head, the next node becomes the new Head.
                Head = node->Next;
            }
            else
            {
                // If we're in the middle of the list, then the next pointer of the previous
                // node should point around the node we're removing.
                prevNode->Next = node->Next;
            }

            // Return the node.
            return node;
        }

        // The current node becomes the previous node for our next iteration.
        prevNode = node;
    }

    // No matches were found, so return 0.
    return 0;
}

//-----------------------------------------------------------------------------
/// \brief Round up the desired number of bytes to allocate to an aligned value.
///
/// \param numBytesRequested - The size of the desired memory block.
///
/// \return The number of bytes to allocate.
//-----------------------------------------------------------------------------
int MemMgrClass::NumBytesToAllocate(int numBytesRequested)
{
    unsigned int mask;
    int numBytesToAllocate;
    int allocationWordSizeInBytes;

    // Compute the word size in bytes.
    allocationWordSizeInBytes = sizeof(int);

    // We'll use this in the next few operations.
    mask = (unsigned int)(allocationWordSizeInBytes - 1);

    // Adjust for the node header and add "mask" bytes to adjust if not on a word boundary.
    numBytesToAllocate = numBytesRequested + (int)sizeof(NodeHeaderClass) + (int)mask;

    // Round down to make sure we are on a word boundary.
    numBytesToAllocate &= (int)~mask;

    // Return the number of bytes requested plus overhead.
    return numBytesToAllocate;
}

//-----------------------------------------------------------------------------
/// \brief Allocate a memory block.
///
/// We first try to find a matching block size in the block list. If we don't
/// find a match, then we try to carve out a block from the memory array. If
/// there is no room left in the memory array, then an error is generated.
///
/// Note: This flag is experimental and may be removed:
/// DynamicMemoryAllocationNotAllowedFlag. The idea here is that when the system
/// quiesces, we will only recycle blocks and disallow carving out new blocks.
///
/// \param numBytesRequested - The number of bytes requested.
///
/// \return A pointer to the memory block.
//-----------------------------------------------------------------------------
void *MemMgrClass::Allocate(int numBytesRequested)
{
    MemNodeClass *node;

    // Try to allocate from a list first, since it's faster and preserves free memory space.
    if ((node = AllocateFromList(numBytesRequested)) != 0)
    {
        // We need to preserve the node header, so the user's free space begins below the
        // header.
        return node->UserArea();
    }
    else if (TicsFlags.IsSet(DynamicMemoryAllocationNotAllowedFlag))
    {
        ErrorHandler.Report(ErrorDynamicMemoryAllocationIsBlocked);
    }
    else if ((node = AllocateFromMemory(numBytesRequested)) != 0)
    {
        // We need to preserve the node header, so the user's free space begins below the
        // header.
        return node->UserArea();
    }
    else
    {
        // Couldn't allocate, so report an error.
        ErrorHandler.Report(ErrorCouldNotAllocateMemory);
    }

    // This statement will never be reached.
    return 0;
}

//-----------------------------------------------------------------------------
/// \brief Allocate a fixed block from a memory block list.
///
/// \param numBytesRequested - The block size of the requested node.
///
/// \return A pointer to the node if found, otherwise, 0.
//-----------------------------------------------------------------------------
MemNodeClass *MemMgrClass::AllocateFromList(int numBytesRequested)
{
    // Return a pointer to a block of the desired size or zero if not found.
    return NodeList.Remove(numBytesRequested);
}

//-----------------------------------------------------------------------------
/// \brief Carve out a new memory block from the memory array.
///
/// \param numBytesRequested - The block size of the requested memory block.
///
/// \return A pointer to the memory node if memory is available, otherwise, 0.
//-----------------------------------------------------------------------------
MemNodeClass *MemMgrClass::AllocateFromMemory(int numBytesRequested)
{
    char *p;
    int numBytesToAllocate;
    MemNodeClass *node;

    // Adjust the requested byte count. NumBytesToAllocate() will add the size
    // of the header and round up to the nearest word.
    numBytesToAllocate = NumBytesToAllocate(numBytesRequested);

    // numBytesToAllocate must be in multiples of words.
    if ((numBytesToAllocate & (sizeof(int) - 1)) != 0)
    {
        ErrorHandler.Report(ErrorByteAllocationRequestMustBeInMultiplesOfWords);
    }

    // Compute the number of bytes available in the memory array.
    NumBytesAvailable = MemorySizeInBytes - CurrentOffset;

    // If this allocation will go past the end of the memory block, then return 0.
    if (numBytesToAllocate <= NumBytesAvailable)
    {
        // The current offset is the start of the allocated memory.
        p = &MemoryStart[CurrentOffset];

        // Update the offset.
        CurrentOffset += numBytesToAllocate;

        // Cast to a node so that we can initialize the header.
        node = (MemNodeClass *)p;

        // Initialize the header.
        node->Initialize(numBytesRequested, this);

        // Return the newly allocated memory block.
        return node;
    }
    else
    {
        // No memory could be allocated, so return 0.
        return 0;
    }
}

//-----------------------------------------------------------------------------
/// \brief Add a block that is no longer in use back to the list.
///
/// \param p - A pointer to the memory block, not including the header.
//-----------------------------------------------------------------------------
void MemMgrClass::DeAllocate(void *p)
{
    // Check for an attempt to delete a null node.
    if (p == 0)
    {
        ErrorHandler.Report(ErrorAttemptToDeleteANullNode);
        return;
    }

    // Convert pointers to integers.
    uintptr_t pValue = uintptr_t(p);
    uintptr_t MemoryStartValue = uintptr_t(MemoryStart);
    uintptr_t MemoryEndValue = uintptr_t(MemoryEnd);

    // Check if p is outside the allocation memory pool.
    if (pValue < MemoryStartValue || pValue > MemoryEndValue)
    {
        ErrorHandler.Report(ErrorAttemptToDeleteANonExistentNode);
        return;
    }

    // Point to the top of the node.
    MemNodeClass *node = (MemNodeClass *)((char *)p - sizeof(NodeHeaderClass));

    // Check the signature to make sure that the node has not been corrupted.
    if (node->SignatureMatches() == false)
    {
        ErrorHandler.Report(ErrorDeAllocationSignatureMismatch);
    }

    // Make sure that we're deallocating to the proper pool.
    if (node->MemMgrMatches(this) == false)
    {
        ErrorHandler.Report(ErrorAttemptToDeallocateToTheWrongPool);
    }

    // Add the node into the free list.
    NodeList.Add(node);
}

//-----------------------------------------------------------------------------
/// \brief Erase the entire memory space.
///
/// \param p - A pointer to the memory block, not including the header.
///
/// Note: We assume that the memory is an array of 32-bit words.
//-----------------------------------------------------------------------------
void MemMgrClass::Erase(void)
{
    int numWords;

    // Make sure memory is made up of 32-bit words.
    if (MemorySizeInBytes & 0x3 != 0)
    {
        ErrorHandler.Report(ErrorMemoryNotInWords);
    }

    // Compute the number of words in the memory array.
    numWords = MemorySizeInBytes / sizeof(int);

    // Fill the memory array with zeros.
    for (int i = 0; i < numWords; i++)
    {
        MemoryStart[i] = 0;
    }
}

//-----------------------------------------------------------------------------
/// \brief Memory block manager constructor.
///
/// \param memoryStart - A pointer to the space to be used for memory block allocation.
/// \param memorySizeInBytes - The size of memory pointed to by parameter 1.
//-----------------------------------------------------------------------------
MemMgrClass::MemMgrClass(void *memoryStart, int memorySizeInBytes)
    : MemoryStart((char *)memoryStart), MemoryEnd(((char *)memoryStart + memorySizeInBytes) - 1),
      CurrentOffset(0), MemorySizeInBytes(memorySizeInBytes), NumBytesAvailable(memorySizeInBytes)
{
    int temp = memorySizeInBytes;
}

//-----------------------------------------------------------------------------
/// \brief Apply various checks to make sure that the list has not been corrupted.
//-----------------------------------------------------------------------------
void ListClass::CheckListIntegrity(void)
{
    int loopCounter = 0;
    NodeClass *node;

    // Do not check if we are not in Safe Mode.
    if (SafeModeIsOff())
    {
        return;
    }

    // Check head and tail pointers.
    if (Head != &ActualHead || Tail != &ActualTail)
    {
        ErrorHandler.Report(ErrorListHeadOrTailCorruption);
    }

    // Head->Prev should point to the tail, and Tail->Next should point to the head.
    if (Head->Prev != Tail || Tail->Next != Head)
    {
        ErrorHandler.Report(ErrorListHeadOrTailLinkageIssue);
    }

    // Check head and tail priorities.
    if (Head->Priority != HeadPriority || Tail->Priority != TailPriority)
    {
        ErrorHandler.Report(ErrorListHeadOrTailPriorityIssue);
    }

    // Make sure that we can traverse the list and check each node.
    for (node = Head->Next, loopCounter = 0; node != Tail; node = node->Next, loopCounter++)
    {
        // Check to see if we have too many nodes in the list.
        if (loopCounter > DefaultMaxNodes)
        {
            ErrorHandler.Report(ErrorMaxNumberOfListNodesExceeded);
        }
    }

    // Make sure that the list's node count matches the number of nodes seen in the loop.
    if (loopCounter != NumNodesInList)
    {
        ErrorHandler.Report(ErrorNumNodesInListIsInvalid);
    }

    // Check if NumNodesInList is in agreement with Head and Tail pointers.
    if ((NumNodesInList == 0 && Head->Next != Tail) || (NumNodesInList != 0 && Head->Next == Tail))
    {
        ErrorHandler.Report(ErrorListNodeCountMismatch);
    }
}

//-----------------------------------------------------------------------------
/// \brief Make checks prior to inserting a msg into a list. Checks for
/// proper insertion of msg a after msg b.
///
/// \param a - The msg to add.
/// \param b - the msg to add after.
//-----------------------------------------------------------------------------
void ListClass::DoInsertSafetyChecks(NodeClass *a, NodeClass *b)
{
    // Return if safe mode is off.
    if (SafeModeIsOff())
    {
        return;
    }

    // Both msgs must be defined.
    if (a == 0 || b == 0)
    {
        ErrorHandler.Report(ErrorArgNotDefined);
    }

    // If msg a is already in a list, then we can't insert it.
    if (a->IsInAList())
    {
        ErrorHandler.Report(ErrorMsgIsAlreadyInAList);
    }

    // Msg b must be in a list.
    if (b->IsInAList() == false)
    {
        ErrorHandler.Report(ErrorDestinationMsgIsNotInAList);
    }

    // Msgs a and b cannot both point to the same msg.
    if (a == b)
    {
        ErrorHandler.Report(ErrorBothArgsPointToTheSameMsg);
    }

    // Msg a can't be the head or tail.
    if (a->Priority >= Head->Priority || a->Priority <= Tail->Priority)
    {
        ErrorHandler.Report(ErrorMsgCannotHaveHeadOrTailPriority);
    }

    // Msg b can't be the Tail - you can't add after the Tail.
    if (b == Tail)
    {
        ErrorHandler.Report(ErrorDestinationMsgCannotBeTheTail);
    }

    // Make sure that the msg b is in this list by comparing msg b's list id to this->Id.
    if (b->ListIdIsValid(Id) == false)
    {
        ErrorHandler.Report(ErrorListIdIsInvalid);
    }

    // Make sure that the list is intact.
    CheckListIntegrity();
}

//-----------------------------------------------------------------------------
/// \brief Check for a valid msg delay.
///
/// Note that a value of 0 is allowed, but it will timeout on the first timer check.
///
/// \param a - The msg to add.
/// \param b - the msg to add after.
///
/// \return true if the delay is within bounds, false otherwise.
//-----------------------------------------------------------------------------
bool DelayIsCorrect(TimerTickType delay)
{
    if (delay < 0 || delay > MaxTimerSize)
    {
        return false;
    }
    else
    {
        return true;
    }
}

//-----------------------------------------------------------------------------
/// \brief Allocate space for a TicsBaseClass object.
///
/// Since virtually all Tics classes inherit from TicsBaseClass, this allows
/// for those classes to override the new operator.
///
/// \param size - The number of bytes to allocate.
///
/// \return A pointer to the allocated memory.
//-----------------------------------------------------------------------------
void *TicsBaseClass::operator new(size_t size)
{
    // Allocate a block of memory for the object.
    void *p = MemMgr.Allocate((int)size);

    return p;
}

//-----------------------------------------------------------------------------
/// \brief Free up space for a TicsBaseClass object.
///
/// Since virtually all Tics classes inherit from TicsBaseClass, this allows
/// for those classes to override the delete operator.
///
/// \param p - A pointer to the allocated space.
//-----------------------------------------------------------------------------
void TicsBaseClass::operator delete(void *p)
{
    // Deallocate the task memory block.
    MemMgr.DeAllocate(p);
}

//-----------------------------------------------------------------------------
/// \brief TicsBaseClass constructor.
///
/// \param p - A pointer to the allocated space.

//-----------------------------------------------------------------------------
TicsBaseClass::TicsBaseClass()
{
    // Object Id starts at 1. Zero is used to indicate that the Id has
    // not been assigned.
    Id = ++IdCounter;

    // The DummyTask acts as the CurrentTask at startup time. It is not actually running.
    // We just need a shell to save the CurrentTask's (i.e. the DummyTask) context into.
    // DummyTask = new DummyTaskClass("DummyTask");

    // The StartupTask is the first task to run after power-on. It performs
    // initialization of Target hardware.
    // StartupTask = new StartupTaskClass("StartupTask");
}

// TicsBaseClass destructor.
TicsBaseClass::~TicsBaseClass()
{
    // Assign a new Id to indicate that the object has been deleted.
    Id = ++IdCounter;
}

//-------------------------Moved functions---------------------------

//-----------------------------------------------------------------------------
/// \brief Initialize the node header with the requested size and memory pool.
///
/// \param numBytesRequested Number of bytes requested by the user.
/// \param memMgrPool        Pointer to the memory‑manager pool.
///
/// Note: The memMgrPool arg and the memMgrPool member variable in
/// NodeHeaderClass are artifacts from a time when we were considering
/// allowing for multiple memory pools.
//-----------------------------------------------------------------------------
void NodeHeaderClass::Initialize(int numBytesRequested, MemMgrClass *memMgrPool)
{
    Next = 0;
    Signature = SignatureValue;
    NumBytesRequested = numBytesRequested;
    MemMgrPool = memMgrPool;
}

//-----------------------------------------------------------------------------
/// \brief Check whether the stored MemMgrPool matches the given pointer.
///
/// \param memMgrPool The memory‑manager pointer to compare.
///
/// \return true if the pointers match; otherwise false.
//-----------------------------------------------------------------------------
bool NodeHeaderClass::MemMgrMatches(MemMgrClass *memMgrPool)
{
    return MemMgrPool == memMgrPool ? true : false;
}

//-----------------------------------------------------------------------------
/// \brief Check whether the stored Signature matches the expected value.
///
/// \return true if the signature matches; otherwise false.
//-----------------------------------------------------------------------------
bool NodeHeaderClass::SignatureMatches() { return Signature == SignatureValue ? true : false; }

//-----------------------------------------------------------------------------
/// \brief Check if the stack size is valid.
///
/// \param stackSizeInBytes - The stack size in bytes to check.
///
/// \returns Returns true if the stack size is valid, false otherwise.
//-----------------------------------------------------------------------------
bool StackClass::StackSizeIsValid(int stackSizeInBytes)
{
    return InRange(MinStackSizeInBytes, MaxStackSizeInBytes, stackSizeInBytes);
}

//-----------------------------------------------------------------------------
/// \brief Check if the user priority is valid.
///
/// \param priority - The user priority to check.
///
/// \returns Returns true if the user priority is valid, false otherwise.
//-----------------------------------------------------------------------------
bool TaskClass::UserPriorityIsValid(int priority)
{
    // If this is a system task, then return.
    if (IsASystemTask())
    {
        return true;
    }

    // So, this is a user task, which means that its priority must be in the range below.
    return InRange(LowPriority, HighPriority, priority);
}

//-----------------------------------------------------------------------------
/// \brief Returns a pointer to a task object, given the task name.
///
/// The task name is a variable length string. It is the first argument
/// of the TaskClass constructor. You may not have noticed it because
/// it is an optional arg and defaults to 0, so you probably won't see
/// it being used in most of the examples. It's main use is for isr code
/// or code that resides in a remote processor that want to send a msg to
/// a Tics task.
///
/// \returns Returns a pointer to the task object with the indicated name.
//-----------------------------------------------------------------------------
TaskClass *TaskListClass::GetTaskPointer(const char *name)
{
    TaskClass *task;

    // Look for the task in the list.
    for (NodeClass *node = Head->Next; node != Tail; node = node->Next)
    {
        // Convert to a TaskClass object.
        task = (TaskClass *)node;

        // Compare the task name to our target name.
        if (StringCompare(name, task->Name))
        {
            return task;
        }
    }
    // If no match is found, report an error.
    ErrorHandler.Report(ErrorNoMatchForTaskName);

    // To make the compiler happy, since we won't return from reporting the error.
    return 0;
}

//-----------------------------------------------------------------------------
/// Helper Functions
//-----------------------------------------------------------------------------

//-----------------------------------------------------------------------------
/// \brief Safe Mode off check function
///
/// \returns true if Safe Mode is off, false otherwise.
//-----------------------------------------------------------------------------
bool SafeModeIsOff() { return TicsFlags.IsClr(SafeModeFlag); }

//-----------------------------------------------------------------------------
/// \brief Safe Mode on check function
///
/// \returns true if Safe Mode is on, false otherwise.
//-----------------------------------------------------------------------------
bool SafeModeIsOn() { return TicsFlags.IsSet(SafeModeFlag); }

//-----------------------------------------------------------------------------
/// \brief Update the CurrentTask.
///
//-----------------------------------------------------------------------------
void UpdateCurrentTask(TaskClass *nextTask)
{
    // Update CurrentTask.
    CurrentTask = nextTask;

    // Update the session number.
    TicsBaseClass::SessionNum++;
}

//-----------------------------------------------------------------------------
/// A task is started by pushing its start address onto its stack, and popping
/// it off the stack when it is its turn to run. However, since each stack slot
/// can hold only one word, an address like MyTask->Task() will not fit, since
/// it is 2 words in size in C++. To solve this problem, we prime the task's
/// stack with a C function instead (referred to as the "trampoline" function)
/// which is only one word in size, and call the C++ member function from within
/// the trampoline function.
//-----------------------------------------------------------------------------
void TrampolineToNewTask()
{
    // Update the current task to the task we are now starting.
    UpdateCurrentTask(NextTask);

    // Check the stack for overflow, etc.
    CurrentTask->Stack.Check();

    // Start the new task.
    CurrentTask->Task();

    // If we come here, have returned from a task, which is not allowed.
    ErrorHandler.Report(ErrorAttemptToReturnFromATask);
}

//-----------------------------------------------------------------------------
/// \brief Computes the modular difference between two numbers.
///
/// Given the args a and b, compute the modular difference of a - b.
///
/// \param a The minuend (leftmost number).
/// \param b The subtrahend (rightmost number).
///
/// \return Returns the modular difference a - b.
//-----------------------------------------------------------------------------

int ModularSubtract(uintptr_t a, uintptr_t b, uintptr_t modulus)
{
    uintptr_t modularDiff;

    // Use conventional subtraction if a > b.
    if (a >= b)
    {
        // Compute the modular difference if a is larger.
        modularDiff = a - b;
    }
    else
    {
        // Compute the modular difference if a is smaller.
        modularDiff = (a + modulus) - b;
    }

    // Return the modular difference.
    return (int)modularDiff;
}

//-----------------------------------------------------------------------------
/// \brief Rounds a number bytes up to a byte count that is a multiple of
/// sizeof(int) (typically 4).
///
/// \param numBytes - The number of bytes to increase to a multiple of
/// sizeof(int).
///
/// \return Returns the adjusted byte count.
//-----------------------------------------------------------------------------
unsigned int RoundUpToSizeofInt(unsigned int numBytes)
{
    unsigned int adjustedByteCount;
    unsigned int mask;

    // Get the mask, which is also used move to the next highest multiple of sizeof(int).
    mask = sizeof(unsigned int) - 1;

    // Adjust the data size to be a multiple of Sizeof(int).
    adjustedByteCount = (numBytes + mask) & ~(mask);

    // Return the size adjusted to a multiple of sizeof(int).
    return adjustedByteCount;
}

//-----------------------------------------------------------------------------
/// \brief Dummy task used as the CurrentTask when the first task switch after
/// power-on is run.
///
/// When Tics first comes up, there is a task switch to the StartupTask. When
/// a task switch occurs, the currently running task's registers must be
/// saved before switching to a new task. The problem is, when the system
/// powers up there is no CurrentTask running, so even though the DummyTask
/// is not actually running, it can serve as the CurrentTask so that its
/// registers can be saved on its stack, after which the StartupTask can run.
/// The DummyTask never runs again. Its only purpose is to be the CurrentTask
/// when Tics starts up because the task switching code assumes a CurrentTask.
/// THis allows the StartupTask to be switched in.
//-----------------------------------------------------------------------------
DummyTaskClass::DummyTaskClass(const char *name)
    : TaskClass(name, DummyTaskPriority, (DoNotScheduleTaskOnCreationFlag | SystemTaskFlag))
{
    // Define the CurrentTask so the task switch to StartupTask can happen.
    CurrentTask = this;
}

//-----------------------------------------------------------------------------
/// End namespace TicsNameSpace
//-----------------------------------------------------------------------------
} // namespace TicsNameSpace
