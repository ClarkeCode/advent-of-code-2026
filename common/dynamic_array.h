#ifndef DYNAMIC_ARRAY_H
#define DYNAMIC_ARRAY_H

#include <stddef.h>  //size_t
#include <stdbool.h> //bool

#ifndef RCAPI
#define RCAPI static inline
#endif

#ifndef DA_GROWTH_FACTOR
#define DA_GROWTH_FACTOR 2
#endif

#ifndef DA_INITIAL_CAPACITY
#define DA_INITIAL_CAPACITY 32
#endif


//A generic dynamic array which stores its data internally
//
//Note:
//	- External code should treat struct members as read-only
//	- Any pointers to array data should be considered invalid after any mutating function is called; data may have been overwritten or relocated.
//	- Initial heap-allocation is deferred until the first element is stored
//	- Removal of an item does not guarantee that its data is no longer in program memory. If you want to clear sensitive data, call `DA_erase_data` before removal
//	- Not designed for use across threads
typedef struct {
	void* data; 
	size_t len; //Stored elements
	size_t capacity; //Current maximum capacity in data elements
	size_t element_width; //Size of one element, in bytes
} DynamicArray;

//For use with printf-like functions
#define DA_FMT "DynamicArray<len=%zu, capacity=%zu, element_width=%zu>"
//For use with printf-like functions
#define DA_FMT_PSPLAT(da_ptr) (da_ptr)->len, (da_ptr)->capacity, (da_ptr)->element_width

//Create a dynamic array to store items of the specified type
#define DA_init(type) _DA_init(sizeof(type))
RCAPI DynamicArray _DA_init(size_t element_width);
RCAPI void DA_reset(DynamicArray* da);
RCAPI void DA_free(DynamicArray* da);


RCAPI bool   DA_is_empty(const DynamicArray* da);
RCAPI size_t DA_last_index(const DynamicArray* da);
RCAPI size_t DA_index_of(const DynamicArray* da, void* item);
RCAPI void*  DA_get(const DynamicArray* da, size_t index);


RCAPI void* DA_push(DynamicArray* da, void* item);
RCAPI void* DA_insert(DynamicArray* da, size_t index, void* item);
RCAPI void* DA_push_many(DynamicArray* da, void* items, size_t num_items);
RCAPI void* DA_insert_many(DynamicArray* da, size_t index, void* items, size_t num_items);


RCAPI void* DA_pop(DynamicArray* da);
RCAPI void  DA_pop_many(DynamicArray* da, size_t num_items);
RCAPI void  DA_remove_ordered(DynamicArray* da, size_t index);
RCAPI void  DA_remove_unordered(DynamicArray* da, size_t index);
RCAPI void  DA_erase_data(DynamicArray* da, size_t index);



#ifdef DYNAMIC_ARRAY_IMPL

#include <stdint.h> //SIZE_MAX
#include <string.h> //memcpy/memmove, explicit_bzero*
#include <stdlib.h> //realloc/free


//Returns pointer to element at `index`. Caller must ensure that `index` is valid
RCAPI void* _DA_element_at_index(const DynamicArray* da, size_t index) {
	return ((char*)da->data + (index * da->element_width));
}

//Largest indexable amount of indices for this dynamic array
RCAPI size_t _DA_max_elements(const DynamicArray* da) {
	return SIZE_MAX / da->element_width;
}

//Resizes backing allocation to `desired_capacity` elements
//A `desired_capacity` of 0 will attempt to allocate memory for DA_INITIAL_CAPACITY elements
//On failure, returns NULL
RCAPI void* _DA_change_capacity(DynamicArray* da, size_t desired_capacity) {
	if (desired_capacity == 0) {
		desired_capacity = DA_INITIAL_CAPACITY;
	}
	if (desired_capacity > _DA_max_elements(da)) return NULL;

	void* new_data = realloc(da->data, da->element_width * desired_capacity);
	if (!new_data) { //If realloc fails, do not replace the existing data pointer or change capacity
		return NULL;
	}

	da->data = new_data;
	da->capacity = desired_capacity;
	if (da->len > desired_capacity) {
		da->len = desired_capacity;
	}
	return new_data;
}

//Move a block of `data_block_length` elements from `initial_index` to `desired_index`
//Note: The start and end position of the data block may overlap
//Note: indices and block length are not bounds checked, caller must ensure the movement is valid
RCAPI void _DA_move_data_block(DynamicArray* da, size_t initial_index, size_t desired_index, size_t data_block_length) {
	memmove(
		_DA_element_at_index(da, desired_index),
		_DA_element_at_index(da, initial_index),
		data_block_length * da->element_width
	);
}




//Create a dynamic array to store items that have a width of `element_width` bytes
RCAPI DynamicArray _DA_init(size_t element_width) {
	return (DynamicArray){
		.data = NULL,
		.len = 0,
		.capacity = 0,
		.element_width = (element_width != 0) ? element_width : 1,
	};
}

//Empty a dynamic array without freeing memory
RCAPI void DA_reset(DynamicArray* da) {
	if (!da) return;
	da->len = 0;
}

//Empty a dynamic array and free allocated memory
RCAPI void DA_free(DynamicArray* da) {
	if (!da) return;
	if (da->data) {
		free(da->data);
		da->data = NULL;
	}
	da->capacity = 0;
	da->len = 0;
}




//Returns `true` if called on NULL, or a dynamic array with length `0`, `false` otherwise.
RCAPI bool DA_is_empty(const DynamicArray* da) {
	if (!da) return true;
	return da->len == 0;
}

//Returns the last occupied index, or 0 if empty
RCAPI size_t DA_last_index(const DynamicArray* da) {
	return (!DA_is_empty(da)) ? da->len - 1 : 0;
}

//Returns the index of the addressed element in the dynamic array
RCAPI size_t DA_index_of(const DynamicArray* da, void* item) {
	if ( //Check array is valid, and the address is within the stored data
		!da ||
		(size_t)item < (size_t)da->data ||
		(size_t)item >= (size_t)da->data + (da->len * da->element_width)
	) return 0;

	return ((char*)item - (char*)da->data) / da->element_width;
}



//Returns pointer to element at `index`. Return is NULL if `index` is not valid.
RCAPI void* DA_get(const DynamicArray* da, size_t index) {
	if (!da) return NULL;
	if (index >= da->len) return NULL;
	return _DA_element_at_index(da, index);
}




//Store `item` at the end of the dynamic array.
//Returns a pointer to the stored element, or NULL if the dynamic array fails to store the item.
//Note: `item` must not be a pointer to data within the dynamic array
//Note: `item` must point to data whose size matches the `element_width` of the dynamic array
RCAPI void* DA_push(DynamicArray* da, void* item) {
	if (!da) return NULL;
	return DA_insert(da, da->len, item);
}

//Store `item` at the specified index.
//Returns a pointer to the stored element, or NULL if the dynamic array fails to store the item.
//Note: `item` must not be a pointer to data within the dynamic array
//Note: `item` must point to data whose size matches the `element_width` of the dynamic array
RCAPI void* DA_insert(DynamicArray* da, size_t index, void* item) {
	return DA_insert_many(da, index, item, 1);
}





//Returns true if `a + b` would overflow `SIZE_MAX`
bool _SIZE_T_Sum_Overflow(size_t a, size_t b) {
	return a > SIZE_MAX - b;
}

bool _SIZE_T_Multiply_Overflow(size_t a, size_t b) {
	if (b == 0) return false;
	return a > SIZE_MAX / b;
}

void* _GrowIfNecessary(DynamicArray* da, size_t num_additional) {
	if (_SIZE_T_Sum_Overflow(da->len, num_additional)) return NULL; //Can't represent quantity: fail

	size_t newlength = da->len + num_additional;
	size_t maxlength = _DA_max_elements(da);
	if (newlength > maxlength) return NULL; //New length cannot be stored
	if (newlength <= da->capacity) return da->data; //Already enough capacity: no action needed

	if (newlength == maxlength) {
		return _DA_change_capacity(da, maxlength);
	}

	size_t desired_capacity = (da->len != 0 ? da->len : DA_INITIAL_CAPACITY);
	while (desired_capacity < newlength) {
		//Use max length if normal growth (`desired_capacity * DA_GROWTH_FACTOR`) would exceed maximum
		if (desired_capacity > maxlength / DA_GROWTH_FACTOR) {
			desired_capacity = maxlength;
			break;
		}
		desired_capacity *= DA_GROWTH_FACTOR;
	}
	return _DA_change_capacity(da, desired_capacity);
}

//Store specified number of `items` at the end of the dynamic array.
//Returns a pointer to the first stored element, or NULL if the dynamic array fails to store items.
//Note: `items` must not be a pointer to data within the dynamic array
//Note: `items` must point to data whose size matches the `element_width` of the dynamic array
RCAPI void* DA_push_many(DynamicArray* da, void* items, size_t num_items) {
	return DA_insert_many(da, da->len, items, num_items);
}

//Store specified number of `items` at the specified index.
//Returns a pointer to the first stored element, or NULL if the dynamic array fails to store items.
//Note: `items` must not be a pointer to data within the dynamic array
//Note: `items` must point to data whose size matches the `element_width` of the dynamic array
RCAPI void* DA_insert_many(DynamicArray* da, size_t index, void* items, size_t num_items) {
	if (!da || !items)   return NULL; //Invalid pointers
	if (index > da->len) return NULL; //Invalid index
	if (num_items == 0)  return NULL; //Can't insert 0 items
	if (_SIZE_T_Multiply_Overflow(da->element_width, num_items)) return NULL; //Can't represent byte length of items


	if (!_GrowIfNecessary(da, num_items)) return NULL;
	
	//Move stored data out of the way when not inserting at the 'back'
	if (index < da->len) {
		_DA_move_data_block(da, index, index + num_items, (da->len - index));
	}

	void* inserted_items = memcpy(_DA_element_at_index(da, index), items, da->element_width * num_items);
	da->len += num_items;
	return inserted_items;
}















//Remove the last item from the dynamic array.
//Returns an ephemeral pointer to the removed element or NULL if the dynamic array is empty.
//Note: pointer to popped item should be considered invalid after any mutating function; data may have been relocated or overwritten.
RCAPI void* DA_pop(DynamicArray* da) {
	if (DA_is_empty(da)) {
		return NULL;
	}

	void* popped_item = _DA_element_at_index(da, DA_last_index(da));
	da->len--;
	return popped_item;
}

//Remove specified number of items from the end of the dynamic array.
//Note: the dynamic array will be emptied if `num_items` is greater than its length
RCAPI void DA_pop_many(DynamicArray* da, size_t num_items) {
	if (!da) return;

	da->len = (num_items < da->len) ? da->len - num_items : 0;
}

//Remove item at `index` while preserving the order of all other items.
//Note: reordering elements may be more expensive with very long dynamic arrays; use `DA_remove_unordered` if quick removal is necessary.
//Note: removed item is not guaranteed to be overwritten; call `DA_erase_data` before removal of sensitive data.
RCAPI void DA_remove_ordered(DynamicArray* da, size_t index) {
	if (DA_is_empty(da) || index >= da->len) return;
	if (index == DA_last_index(da) || da->len == 1) {
		da->len--;
		return;
	}

	_DA_move_data_block(da, index+1, index, (da->len - index - 1));
	da->len--;
}

//Remove item at `index` by moving last element; does not guarantee order of other items.
//Note: removed item is not guaranteed to be overwritten; call `DA_erase_data` before removal of sensitive data.
RCAPI void DA_remove_unordered(DynamicArray* da, size_t index) {
	if (DA_is_empty(da) || index >= da->len) return;
	if (da->len <= 1) {
		da->len = 0;
		return;
	}

	_DA_move_data_block(da, DA_last_index(da), index, 1);
	da->len--;
}

//Erase data at `index`.
//This does not remove the item from the dynamic array.
RCAPI void DA_erase_data(DynamicArray* da, size_t index) {
	if (DA_is_empty(da) || index >= da->len) return;
	void* addr = DA_get(da, index);
	if (!addr) return;
	
	//Using glibc's `explicit_bzero` because memset can be optimized out: https://en.cppreference.com/c/string/byte/memset#Notes
	//If targeting C23 or later standards, you may want to use the standard function `memset_explicit` instead
	explicit_bzero(addr, da->element_width);
}

#endif //DYNAMIC_ARRAY_IMPL
#endif //DYNAMIC_ARRAY_H
