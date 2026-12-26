#include "cape_list.h"

// cape includes
#include "sys/cape_types.h"

//-----------------------------------------------------------------------------

struct CapeListNode_s
{
  
  void* data;
  
  CapeListNode next;
  
  CapeListNode prev;
};

//-----------------------------------------------------------------------------

struct CapeList_s
{
  
  fct_cape_list_onDestroy onDestroy;
  
  CapeListNode fpos;   // first position
  
  CapeListNode lpos;   // last position (for fast add)
  
  unsigned long size;
  
};

//-----------------------------------------------------------------------------

CapeList cape_list_new (fct_cape_list_onDestroy onDestroy)
{
  CapeList self = CAPE_NEW(struct CapeList_s);
  
  self->onDestroy = onDestroy;
  self->fpos = NULL;
  self->lpos = NULL;
  
  self->size = 0;
  
  return self;
}

//-----------------------------------------------------------------------------

void cape_list_clr (CapeList self)
{
  CapeListCursor cursor;
  
  cape_list_cursor_init (self, &cursor, CAPE_DIRECTION_FORW);
  
  while (cape_list_cursor_next (&cursor))
  {
    cape_list_cursor_erase (self, &cursor);
  }
}

//-----------------------------------------------------------------------------

void cape_list_del (CapeList* p_self)
{
  if (*p_self)
  {
    CapeList self = *p_self;
    
    cape_list_clr (self);	
    
    CAPE_DEL(p_self, struct CapeList_s);
  }
}

//-----------------------------------------------------------------------------

CapeListNode cape_list_push_back (CapeList self, void* data)
{
  CapeListNode node = CAPE_NEW(struct CapeListNode_s);
  
  node->data = data;
  
  node->next = NULL; // last element
  node->prev = self->lpos;
  
  // assign next node at last element
  if (self->lpos)
  {
    self->lpos->next = node;
  }
  
  // set new last element
  self->lpos = node;
  
  // if we don't have a first element, set it now
  if (self->fpos == NULL)
  {
    self->fpos = node;
  }
  
  self->size++;
  
  return node;
}

//-----------------------------------------------------------------------------

CapeListNode cape_list_push_front (CapeList self, void* data)
{
  CapeListNode node = CAPE_NEW(struct CapeListNode_s);
  
  node->data = data;
  
  node->next = self->fpos;
  node->prev = NULL;  // first element
  
  // assign next node at first element
  if (self->fpos)
  {
    self->fpos->prev = node;
  }
  
  // set new last element
  self->fpos = node;
  
  // if we don't have a last element, set it now
  if (self->lpos == NULL)
  {
    self->lpos = node;
  }
  
  self->size++;
  
  return node;
}

//-----------------------------------------------------------------------------

unsigned long cape_list_size (CapeList self)
{
  return self->size;
}

//-----------------------------------------------------------------------------

int cape_list_empty (CapeList self)
{
  return self->fpos == NULL;
}

//-----------------------------------------------------------------------------

int cape_list_hasContent (CapeList self)
{
  return self->fpos != NULL;
}

//-----------------------------------------------------------------------------

void* cape_list_position (CapeList self, int position)
{
    CapeListNode node;

    if (!self || position < 0 || (unsigned long) position >= self->size)
    {
        return NULL;
    }

    // Traverse from the closer end.

    if ((unsigned long) position <= self->size / 2)
    {
        node = self->fpos;

        while (position-- > 0)
        {
            node = node->next;
        }
    }
    else
    {
        unsigned long offset = self->size - 1 - (unsigned long) position;

        node = self->lpos;

        while (offset-- > 0)
        {
            node = node->prev;
        }
    }

    return node->data;
}

//-----------------------------------------------------------------------------

CapeListNode cape_list_push_max (CapeList self, void* data, number_t max_size)
{
    CapeListNode node = cape_list_push_back (self, data);

    while (max_size > 0 && self->size > max_size)
    {
        CapeListNode first = self->fpos;
        CapeListNode next = first->next;
        void* data_to_delete = first->data;

        self->fpos = next;

        if (next)
        {
            next->prev = NULL;
        }
        else
        {
            self->lpos = NULL;
        }

        self->size--;

        CAPE_DEL (&first, struct CapeListNode_s);

        if (data_to_delete && self->onDestroy)
        {
            self->onDestroy (data_to_delete);
        }
    }

    return node;
}

//-----------------------------------------------------------------------------

CapeListNode cape_list_find_first (CapeList self, void* data)
{
    CapeListNode node;

    if (!self)
    {
        return NULL;
    }

    node = self->fpos;

    while (node)
    {
        if (node->data == data)
        {
            return node;
        }

        node = node->next;
    }

    return NULL;
}

//-----------------------------------------------------------------------------

void* cape_list_node_data (CapeListNode node)
{
  return node->data;
}

//-----------------------------------------------------------------------------

void* cape_list_node_extract (CapeList self, CapeListNode node)
{
  void* ret = NULL;
  
  if (node)
  {
    CapeListNode prev = node->prev;
    CapeListNode next = node->next;
    
    if (prev)
    {
      prev->next = next;
    }
    else
    {
      // this was the first node
      self->fpos = next;
    }
    
    if (next)
    {
      next->prev = prev;
    }
    else
    {
      // this was the last node
      self->lpos = prev;
    }
    
    ret = node->data;
    
    CAPE_DEL(&node, struct CapeListNode_s);
    
    if (self->size > 0)
    {
      self->size--;
    }
  }
  
  return ret;
}

//-----------------------------------------------------------------------------

void cape_list_node_erase (CapeList self, CapeListNode node)
{
  void* data = cape_list_node_extract (self, node);
  
  if (data && self->onDestroy)
  {
    self->onDestroy (data);
  }
}

//-----------------------------------------------------------------------------

CapeListNode cape_list_node_next (CapeListNode node)
{
  if (node)
  {
    return node->next;
  }
  else
  {
    return NULL;
  }
}

//-----------------------------------------------------------------------------

CapeListNode cape_list_front (CapeList self)
{
  return self->fpos;
}

//-----------------------------------------------------------------------------

CapeListNode cape_list_back (CapeList self)
{
  return self->lpos;
}

//-----------------------------------------------------------------------------

void cape_list_node_swap (CapeListNode node1, CapeListNode node2)
{
  if (node1 && node2)
  {
    void* h = node1->data;
    
    node1->data = node2->data;
    node2->data = h;
  }
}

//-----------------------------------------------------------------------------

void cape_list_node_reposition (CapeList self, CapeListNode node, fct_cape_list_onCompare on_cmp)
{
    CapeListNode current;

    if (!self || !node || !on_cmp || self->size < 2)
    {
        return;
    }

    // Check whether the node is already correctly positioned.

    if ((!node->prev || on_cmp (node->data, node->prev->data) >= 0) &&
        (!node->next || on_cmp (node->data, node->next->data) <= 0))
    {
        return;
    }

    // Find the new position by traversing backwards.

    if (node->prev && on_cmp (node->data, node->prev->data) < 0)
    {
        current = node->prev;

        while (current && on_cmp (node->data, current->data) < 0)
        {
            current = current->prev;
        }

        // Unlink the node.

        if (node->prev)
        {
            node->prev->next = node->next;
        }
        else
        {
            self->fpos = node->next;
        }

        if (node->next)
        {
            node->next->prev = node->prev;
        }
        else
        {
            self->lpos = node->prev;
        }

        // Insert after the last smaller or equal element.

        if (current)
        {
            node->prev = current;
            node->next = current->next;

            if (current->next)
            {
                current->next->prev = node;
            }
            else
            {
                self->lpos = node;
            }

            current->next = node;
        }
        else
        {
            // Insert at the beginning.

            node->prev = NULL;
            node->next = self->fpos;

            self->fpos->prev = node;
            self->fpos = node;
        }
    }
    // Find the new position by traversing forwards.
    else if (node->next && on_cmp (node->data, node->next->data) > 0)
    {
        current = node->next;

        while (current && on_cmp (node->data, current->data) > 0)
        {
            current = current->next;
        }

        // Unlink the node.

        if (node->prev)
        {
            node->prev->next = node->next;
        }
        else
        {
            self->fpos = node->next;
        }

        if (node->next)
        {
            node->next->prev = node->prev;
        }
        else
        {
            self->lpos = node->prev;
        }

        // Insert before the first larger or equal element.

        if (current)
        {
            node->next = current;
            node->prev = current->prev;

            if (current->prev)
            {
                current->prev->next = node;
            }
            else
            {
                self->fpos = node;
            }

            current->prev = node;
        }
        else
        {
            // Append at the end.

            node->prev = self->lpos;
            node->next = NULL;

            self->lpos->next = node;
            self->lpos = node;
        }
    }
}

//-----------------------------------------------------------------------------

CapeList cape_list_slice_extract (CapeList self, CapeListNode nodeFrom, CapeListNode nodeTo)
{
    CapeList slice;
    CapeListNode current;
    CapeListNode prev;
    CapeListNode next;
    unsigned long count = 0;

    if (!self || !self->fpos)
    {
        return NULL;
    }

    // Resolve the range boundaries.

    if (!nodeFrom)
    {
        nodeFrom = self->fpos;
    }

    if (!nodeTo)
    {
        nodeTo = self->lpos;
    }

    // Verify that both boundaries belong to this list and that
    // nodeTo is reachable from nodeFrom.

    current = nodeFrom;

    while (current && current != nodeTo)
    {
        count++;
        current = current->next;
    }

    if (!current)
    {
        return NULL;
    }

    count++;

    // Create the slice.

    slice = CAPE_NEW (struct CapeList_s);

    slice->onDestroy = self->onDestroy;
    slice->fpos = nodeFrom;
    slice->lpos = nodeTo;
    slice->size = count;

    // Remember the surrounding nodes.

    prev = nodeFrom->prev;
    next = nodeTo->next;

    // Detach the extracted range from the original list.

    if (prev)
    {
        prev->next = next;
    }
    else
    {
        self->fpos = next;
    }

    if (next)
    {
        next->prev = prev;
    }
    else
    {
        self->lpos = prev;
    }

    // Terminate the extracted slice.

    nodeFrom->prev = NULL;
    nodeTo->next = NULL;

    self->size -= count;

    return slice;
}

//-----------------------------------------------------------------------------

void cape_list_sort (CapeList self, fct_cape_list_onCompare onCompare)
{
  CapeListNode list = self->fpos;
  CapeListNode tail;
  CapeListNode p;
  CapeListNode q;
  CapeListNode e;
  
  int insize = 1;
  int psize, qsize;
  int nmerges;
  
  // do some prechecks
  if (onCompare == NULL)
  {
    return;
  }
  
  if (list == NULL)
  {
    return;
  }
  
  while (1)
  {
    p = list;
    
    list = NULL;
    tail = NULL;
    
    nmerges = 0;
    
    while (p)
    {
      nmerges++;
      
      q = p;
      psize = 0;
      
      {
        int i;
        for (i = 0; i < insize; i++)
        {
          psize++;
          q = q->next;
          
          if (!q) break;
        }
      }
      
      qsize = insize;
      
      while (psize > 0 || (qsize > 0 && q))
      {
        if (psize == 0)
        {
          e = q;
          q = q->next;
          qsize--;
        }
        else if (qsize == 0 || !q)
        {
          e = p;
          p = p->next;
          psize--;
        }
        else if (onCompare(p->data, q->data) <= 0)
        {
          e = p;
          p = p->next;
          psize--;
        }
        else
        {
          e = q;
          q = q->next;
          qsize--;
        }
        
        if (tail)
        {
          tail->next = e;
        }
        else
        {
          list = e;
        }
        
        e->prev = tail;
        tail = e;
      }
      
      p = q;
    }
    
    tail->next = NULL;
    
    if (nmerges <= 1)
    {
      self->fpos = list;
      self->lpos = tail;
      return;
    }
    
    insize *= 2;
  }
}

//-----------------------------------------------------------------------------

CapeListNode cape_list_insert (CapeList self, void* data, fct_cape_list_onCompare on_compare)
{
    CapeListNode node;
    CapeListNode current;

    if (NULL == on_compare)
    {
        return cape_list_push_back (self, data);
    }

    node = CAPE_NEW (struct CapeListNode_s);

    node->data = data;
    node->next = NULL;
    node->prev = NULL;

    current = self->fpos;

    while (current)
    {
        if (on_compare (data, current->data) < 0)
        {
            // Insert before the current node.

            node->next = current;
            node->prev = current->prev;

            if (current->prev)
            {
                current->prev->next = node;
            }
            else
            {
                self->fpos = node;
            }

            current->prev = node;

            self->size++;

            return node;
        }

        current = current->next;
    }

    // No larger element found. Append at the end.

    node->prev = self->lpos;

    if (self->lpos)
    {
        self->lpos->next = node;
    }
    else
    {
        self->fpos = node;
    }

    self->lpos = node;

    self->size++;

    return node;
}

//-----------------------------------------------------------------------------

void cape_list_distinct (CapeList self, fct_cape_list_onCompare on_compare)
{
    CapeListNode current;

    if (!self || !on_compare)
    {
        return;
    }

    current = self->fpos;

    while (current)
    {
        CapeListNode prev = current;
        CapeListNode check = current->next;

        while (check)
        {
            if (on_compare (current->data, check->data))
            {
                CapeListNode next = check->next;

                // Remove the duplicate from the linked list.

                prev->next = next;

                if (next)
                {
                    next->prev = prev;
                }
                else
                {
                    self->lpos = prev;
                }

                // Destroy the duplicate data.

                if (self->onDestroy)
                {
                    self->onDestroy (check->data);
                }

                CAPE_DEL (&check, struct CapeListNode_s);

                self->size--;

                check = next;
            }
            else
            {
                prev = check;
                check = check->next;
            }
        }

        current = current->next;
    }
}

//-----------------------------------------------------------------------------

CapeList cape_list_clone (CapeList orig, fct_cape_list_onClone onClone)
{
  CapeList self = CAPE_NEW(struct CapeList_s);
  
  self->onDestroy = orig->onDestroy;
  self->fpos = NULL;
  self->lpos = NULL;
  
  self->size = 0;
  
  {
    CapeListCursor cursor;
    cape_list_cursor_init (orig, &cursor, CAPE_DIRECTION_FORW);
    
    // iterate to find the correct size
    while (cape_list_cursor_next (&cursor))
    {
      void* data = NULL;
      
      if (onClone)  // if not, the value will be null
      {
        data = onClone (cape_list_node_data (cursor.node));
      }
      
      cape_list_push_back(self, data);
    }
  }

  return self;
}

//-----------------------------------------------------------------------------

void cape_list_node_replace (CapeList self, CapeListNode node, void* data)
{
  if (node)
  {
    if (self->onDestroy)
    {
      self->onDestroy (node->data);
    }
    
    node->data = data;
  }
}

//-----------------------------------------------------------------------------

CapeListCursor* cape_list_cursor_new (CapeList self, int direction)
{
  CapeListCursor* cursor = CAPE_NEW(CapeListCursor);
  
  cape_list_cursor_init (self, cursor, direction);
  
  return cursor;
}

//-----------------------------------------------------------------------------

void cape_list_cursor_del (CapeListCursor** p_cursor)
{
  if (*p_cursor)
  {
    CAPE_DEL (p_cursor, CapeListCursor);
  }
}

//-----------------------------------------------------------------------------

void cape_list_cursor_init (CapeList self, CapeListCursor* cursor, int direction)
{
  if (direction == CAPE_DIRECTION_FORW)
  {
    cursor->node = self->fpos;
  }
  else
  {
    cursor->node = self->lpos;
  }
  
  cursor->position = -1;
  cursor->direction = direction;
}

//-----------------------------------------------------------------------------

int cape_list_cursor_next (CapeListCursor* cursor)
{
  if (cursor->position < 0)
  {
    cursor->position = 0;
    return cursor->node != NULL;
  }
  else
  {
    if (cursor->node)
    {
      // advance position
      cursor->position++;
      
      // grap next node
      cursor->node = cursor->node->next;
      return cursor->node != NULL;
    }
    else
    {
      return 0;
    }
  }
}

//-----------------------------------------------------------------------------

int cape_list_cursor_prev (CapeListCursor* cursor)
{
  if (cursor->position < 0)
  {
    cursor->position = 0;
    return cursor->node != NULL;
  }
  else
  {
    if (cursor->node)
    {
      // advance position
      cursor->position++;
      
      // grap next node
      cursor->node = cursor->node->prev;
      return cursor->node != NULL;
    }
    else
    {
      return 0;
    }
  }
}

//-----------------------------------------------------------------------------

void* cape_list_cursor_extract (CapeList self, CapeListCursor* cursor)
{
    CapeListNode node = cursor->node;
    void* ret = NULL;

    if (node)
    {
        CapeListNode prev = node->prev;
        CapeListNode next = node->next;

        // Unlink from the previous node.

        if (prev)
        {
            prev->next = next;
        }
        else
        {
            self->fpos = next;
        }

        // Unlink from the next node.

        if (next)
        {
            next->prev = prev;
        }
        else
        {
            self->lpos = prev;
        }

        // Adjust the cursor according to the iteration direction.

        if (cursor->direction == CAPE_DIRECTION_FORW)
        {
            if (prev)
            {
                cursor->node = prev;
                cursor->position--;
            }
            else
            {
                cape_list_cursor_init (self, cursor, cursor->direction);
            }
        }
        else
        {
            if (next)
            {
                cursor->node = next;
                cursor->position--;
            }
            else
            {
                cape_list_cursor_init (self, cursor, cursor->direction);
            }
        }

        ret = node->data;

        CAPE_DEL (&node, struct CapeListNode_s);

        self->size--;
    }

    return ret;
}

//-----------------------------------------------------------------------------

void cape_list_cursor_erase (CapeList self, CapeListCursor* cursor)
{
  void* data = cape_list_cursor_extract (self, cursor);
  
  if (data && self->onDestroy)
  {
    self->onDestroy (data);
  }
}

//-----------------------------------------------------------------------------

void cape_list_slice_insert (CapeList self, CapeListCursor* cursor, CapeList* p_slice)
{
    CapeList slice = *p_slice;

    if (!self || !cursor || !slice)
    {
        return;
    }

    CapeListNode fpos = slice->fpos;
    CapeListNode lpos = slice->lpos;

    if (fpos && lpos)
    {
        if (cursor->direction == CAPE_DIRECTION_PREV)
        {
            // Insert before the current cursor position.

            CapeListNode next = cursor->node;
            CapeListNode prev = next ? next->prev : NULL;

            if (prev)
            {
                prev->next = fpos;
            }
            else
            {
                self->fpos = fpos;
            }

            fpos->prev = prev;
            lpos->next = next;

            if (next)
            {
                next->prev = lpos;
            }
            else
            {
                self->lpos = lpos;
            }
        }
        else
        {
            // Insert after the current cursor position.

            CapeListNode prev = cursor->node;
            CapeListNode next = prev ? prev->next : NULL;

            if (prev)
            {
                prev->next = fpos;
            }
            else
            {
                self->fpos = fpos;
            }

            fpos->prev = prev;
            lpos->next = next;

            if (next)
            {
                next->prev = lpos;
            }
            else
            {
                self->lpos = lpos;
            }
        }

        self->size += slice->size;
    }

    // Detach the nodes before deleting the temporary list.

    slice->fpos = NULL;
    slice->lpos = NULL;
    slice->size = 0;

    cape_list_del (p_slice);
}

//-----------------------------------------------------------------------------

void* cape_list_pop_front (CapeList self)
{
  void* data = NULL;
  
  if (self->fpos)
  {
    CapeListNode node = self->fpos;
    CapeListNode next = node->next;
    
    if (next)
    {
      next->prev = NULL;
      self->fpos = next;
    }
    else
    {
      // this was the last node
      self->lpos = NULL;
      self->fpos = NULL;
    }
    
    data = node->data;
    
    CAPE_DEL(&node, struct CapeListNode_s);
    
    if (self->size > 0)
    {
      self->size--;
    }
  }
  
  return data;
}

//-----------------------------------------------------------------------------

void* cape_list_pop_back (CapeList self)
{
  void* data = NULL;
  
  if (self->lpos)
  {
    CapeListNode node = self->lpos;
    CapeListNode prev = node->prev;
    
    if (prev)
    {
      prev->next = NULL;
      self->lpos = prev;
    }
    else
    {
      // this was the last node
      self->lpos = NULL;
      self->fpos = NULL;
    }
    
    data = node->data;
    
    CAPE_DEL(&node, struct CapeListNode_s);
    
    if (self->size > 0)
    {
      self->size--;
    }
  }
  
  return data;
}

//-----------------------------------------------------------------------------
