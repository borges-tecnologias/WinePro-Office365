/* WinRT Windows.Web.Http Implementation
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301, USA
 */

#include "private.h"
#include "wine/debug.h"

WINE_DEFAULT_DEBUG_CHANNEL(web);

/*
 * shortcut: the objects can be created and configured, but every request fails with E_NOTIMPL,
 * implement the requests on top of winhttp once an application needs them.
 */

struct factory
{
    IActivationFactory IActivationFactory_iface;
    IHttpClientFactory IHttpClientFactory_iface;
    LONG ref;
};

struct filter
{
    IHttpBaseProtocolFilter IHttpBaseProtocolFilter_iface;
    IHttpFilter IHttpFilter_iface;
    IClosable IClosable_iface;
    LONG ref;

    boolean allow_auto_redirect;
    boolean allow_ui;
    boolean automatic_decompression;
    boolean use_proxy;
    UINT32 max_connections;
};

static inline struct filter *impl_from_IHttpBaseProtocolFilter( IHttpBaseProtocolFilter *iface )
{
    return CONTAINING_RECORD( iface, struct filter, IHttpBaseProtocolFilter_iface );
}

static HRESULT WINAPI filter_QueryInterface( IHttpBaseProtocolFilter *iface, REFIID iid, void **out )
{
    struct filter *impl = impl_from_IHttpBaseProtocolFilter( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IHttpBaseProtocolFilter ))
        *out = &impl->IHttpBaseProtocolFilter_iface;
    else if (IsEqualGUID( iid, &IID_IHttpFilter ))
        *out = &impl->IHttpFilter_iface;
    else if (IsEqualGUID( iid, &IID_IClosable ))
        *out = &impl->IClosable_iface;
    else
    {
        FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
        *out = NULL;
        return E_NOINTERFACE;
    }

    IInspectable_AddRef( (IInspectable *)*out );
    return S_OK;
}

static ULONG WINAPI filter_AddRef( IHttpBaseProtocolFilter *iface )
{
    struct filter *impl = impl_from_IHttpBaseProtocolFilter( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI filter_Release( IHttpBaseProtocolFilter *iface )
{
    struct filter *impl = impl_from_IHttpBaseProtocolFilter( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    if (!ref) free( impl );
    return ref;
}

static HRESULT WINAPI filter_GetIids( IHttpBaseProtocolFilter *iface, ULONG *iid_count, IID **iids )
{
    FIXME( "iface %p, iid_count %p, iids %p stub!\n", iface, iid_count, iids );
    return E_NOTIMPL;
}

static HRESULT WINAPI filter_GetRuntimeClassName( IHttpBaseProtocolFilter *iface, HSTRING *class_name )
{
    FIXME( "iface %p, class_name %p stub!\n", iface, class_name );
    return E_NOTIMPL;
}

static HRESULT WINAPI filter_GetTrustLevel( IHttpBaseProtocolFilter *iface, TrustLevel *trust_level )
{
    FIXME( "iface %p, trust_level %p stub!\n", iface, trust_level );
    return E_NOTIMPL;
}

static HRESULT WINAPI filter_get_AllowAutoRedirect( IHttpBaseProtocolFilter *iface, boolean *value )
{
    struct filter *impl = impl_from_IHttpBaseProtocolFilter( iface );
    TRACE( "iface %p, value %p.\n", iface, value );
    *value = impl->allow_auto_redirect;
    return S_OK;
}

static HRESULT WINAPI filter_put_AllowAutoRedirect( IHttpBaseProtocolFilter *iface, boolean value )
{
    struct filter *impl = impl_from_IHttpBaseProtocolFilter( iface );
    TRACE( "iface %p, value %d.\n", iface, value );
    impl->allow_auto_redirect = value;
    return S_OK;
}

static HRESULT WINAPI filter_get_AllowUI( IHttpBaseProtocolFilter *iface, boolean *value )
{
    struct filter *impl = impl_from_IHttpBaseProtocolFilter( iface );
    TRACE( "iface %p, value %p.\n", iface, value );
    *value = impl->allow_ui;
    return S_OK;
}

static HRESULT WINAPI filter_put_AllowUI( IHttpBaseProtocolFilter *iface, boolean value )
{
    struct filter *impl = impl_from_IHttpBaseProtocolFilter( iface );
    TRACE( "iface %p, value %d.\n", iface, value );
    impl->allow_ui = value;
    return S_OK;
}

static HRESULT WINAPI filter_get_AutomaticDecompression( IHttpBaseProtocolFilter *iface, boolean *value )
{
    struct filter *impl = impl_from_IHttpBaseProtocolFilter( iface );
    TRACE( "iface %p, value %p.\n", iface, value );
    *value = impl->automatic_decompression;
    return S_OK;
}

static HRESULT WINAPI filter_put_AutomaticDecompression( IHttpBaseProtocolFilter *iface, boolean value )
{
    struct filter *impl = impl_from_IHttpBaseProtocolFilter( iface );
    TRACE( "iface %p, value %d.\n", iface, value );
    impl->automatic_decompression = value;
    return S_OK;
}

static HRESULT WINAPI filter_get_CacheControl( IHttpBaseProtocolFilter *iface, IInspectable **value )
{
    FIXME( "iface %p, value %p stub!\n", iface, value );
    *value = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI filter_get_CookieManager( IHttpBaseProtocolFilter *iface, IInspectable **value )
{
    FIXME( "iface %p, value %p stub!\n", iface, value );
    *value = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI filter_get_ClientCertificate( IHttpBaseProtocolFilter *iface, IInspectable **value )
{
    FIXME( "iface %p, value %p stub!\n", iface, value );
    *value = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI filter_put_ClientCertificate( IHttpBaseProtocolFilter *iface, IInspectable *value )
{
    FIXME( "iface %p, value %p stub!\n", iface, value );
    return E_NOTIMPL;
}

static HRESULT WINAPI filter_get_IgnorableServerCertificateErrors( IHttpBaseProtocolFilter *iface, IInspectable **value )
{
    FIXME( "iface %p, value %p stub!\n", iface, value );
    *value = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI filter_get_MaxConnectionsPerServer( IHttpBaseProtocolFilter *iface, UINT32 *value )
{
    struct filter *impl = impl_from_IHttpBaseProtocolFilter( iface );
    TRACE( "iface %p, value %p.\n", iface, value );
    *value = impl->max_connections;
    return S_OK;
}

static HRESULT WINAPI filter_put_MaxConnectionsPerServer( IHttpBaseProtocolFilter *iface, UINT32 value )
{
    struct filter *impl = impl_from_IHttpBaseProtocolFilter( iface );
    TRACE( "iface %p, value %u.\n", iface, value );
    impl->max_connections = value;
    return S_OK;
}

static HRESULT WINAPI filter_get_ProxyCredential( IHttpBaseProtocolFilter *iface, IInspectable **value )
{
    FIXME( "iface %p, value %p stub!\n", iface, value );
    *value = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI filter_put_ProxyCredential( IHttpBaseProtocolFilter *iface, IInspectable *value )
{
    FIXME( "iface %p, value %p stub!\n", iface, value );
    return E_NOTIMPL;
}

static HRESULT WINAPI filter_get_ServerCredential( IHttpBaseProtocolFilter *iface, IInspectable **value )
{
    FIXME( "iface %p, value %p stub!\n", iface, value );
    *value = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI filter_put_ServerCredential( IHttpBaseProtocolFilter *iface, IInspectable *value )
{
    FIXME( "iface %p, value %p stub!\n", iface, value );
    return E_NOTIMPL;
}

static HRESULT WINAPI filter_get_UseProxy( IHttpBaseProtocolFilter *iface, boolean *value )
{
    struct filter *impl = impl_from_IHttpBaseProtocolFilter( iface );
    TRACE( "iface %p, value %p.\n", iface, value );
    *value = impl->use_proxy;
    return S_OK;
}

static HRESULT WINAPI filter_put_UseProxy( IHttpBaseProtocolFilter *iface, boolean value )
{
    struct filter *impl = impl_from_IHttpBaseProtocolFilter( iface );
    TRACE( "iface %p, value %d.\n", iface, value );
    impl->use_proxy = value;
    return S_OK;
}

static const struct IHttpBaseProtocolFilterVtbl filter_vtbl =
{
    filter_QueryInterface,
    filter_AddRef,
    filter_Release,
    /* IInspectable methods */
    filter_GetIids,
    filter_GetRuntimeClassName,
    filter_GetTrustLevel,
    /* IHttpBaseProtocolFilter methods */
    filter_get_AllowAutoRedirect,
    filter_put_AllowAutoRedirect,
    filter_get_AllowUI,
    filter_put_AllowUI,
    filter_get_AutomaticDecompression,
    filter_put_AutomaticDecompression,
    filter_get_CacheControl,
    filter_get_CookieManager,
    filter_get_ClientCertificate,
    filter_put_ClientCertificate,
    filter_get_IgnorableServerCertificateErrors,
    filter_get_MaxConnectionsPerServer,
    filter_put_MaxConnectionsPerServer,
    filter_get_ProxyCredential,
    filter_put_ProxyCredential,
    filter_get_ServerCredential,
    filter_put_ServerCredential,
    filter_get_UseProxy,
    filter_put_UseProxy,
};

DEFINE_IINSPECTABLE( http_filter, IHttpFilter, struct filter, IHttpBaseProtocolFilter_iface )

static HRESULT WINAPI http_filter_SendRequestAsync( IHttpFilter *iface, IInspectable *request, IInspectable **operation )
{
    FIXME( "iface %p, request %p, operation %p stub!\n", iface, request, operation );
    *operation = NULL;
    return E_NOTIMPL;
}

static const struct IHttpFilterVtbl http_filter_vtbl =
{
    http_filter_QueryInterface,
    http_filter_AddRef,
    http_filter_Release,
    /* IInspectable methods */
    http_filter_GetIids,
    http_filter_GetRuntimeClassName,
    http_filter_GetTrustLevel,
    /* IHttpFilter methods */
    http_filter_SendRequestAsync,
};

DEFINE_IINSPECTABLE_( filter_closable, IClosable, struct filter, filter_from_IClosable, IClosable_iface, &impl->IHttpBaseProtocolFilter_iface )

static HRESULT WINAPI filter_closable_Close( IClosable *iface )
{
    TRACE( "iface %p.\n", iface );
    return S_OK;
}

static const struct IClosableVtbl filter_closable_vtbl =
{
    filter_closable_QueryInterface,
    filter_closable_AddRef,
    filter_closable_Release,
    /* IInspectable methods */
    filter_closable_GetIids,
    filter_closable_GetRuntimeClassName,
    filter_closable_GetTrustLevel,
    /* IClosable methods */
    filter_closable_Close,
};

struct client
{
    IHttpClient IHttpClient_iface;
    IClosable IClosable_iface;
    IHttpFilter *filter;
    LONG ref;
};

static inline struct client *impl_from_IHttpClient( IHttpClient *iface )
{
    return CONTAINING_RECORD( iface, struct client, IHttpClient_iface );
}

static HRESULT WINAPI client_QueryInterface( IHttpClient *iface, REFIID iid, void **out )
{
    struct client *impl = impl_from_IHttpClient( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IHttpClient ))
        *out = &impl->IHttpClient_iface;
    else if (IsEqualGUID( iid, &IID_IClosable ))
        *out = &impl->IClosable_iface;
    else
    {
        FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
        *out = NULL;
        return E_NOINTERFACE;
    }

    IInspectable_AddRef( (IInspectable *)*out );
    return S_OK;
}

static ULONG WINAPI client_AddRef( IHttpClient *iface )
{
    struct client *impl = impl_from_IHttpClient( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI client_Release( IHttpClient *iface )
{
    struct client *impl = impl_from_IHttpClient( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    if (!ref)
    {
        if (impl->filter) IHttpFilter_Release( impl->filter );
        free( impl );
    }
    return ref;
}

static HRESULT WINAPI client_GetIids( IHttpClient *iface, ULONG *iid_count, IID **iids )
{
    FIXME( "iface %p, iid_count %p, iids %p stub!\n", iface, iid_count, iids );
    return E_NOTIMPL;
}

static HRESULT WINAPI client_GetRuntimeClassName( IHttpClient *iface, HSTRING *class_name )
{
    FIXME( "iface %p, class_name %p stub!\n", iface, class_name );
    return E_NOTIMPL;
}

static HRESULT WINAPI client_GetTrustLevel( IHttpClient *iface, TrustLevel *trust_level )
{
    FIXME( "iface %p, trust_level %p stub!\n", iface, trust_level );
    return E_NOTIMPL;
}

static HRESULT WINAPI client_DeleteAsync( IHttpClient *iface, IUriRuntimeClass *uri, IInspectable **operation )
{
    FIXME( "iface %p, uri %p, operation %p stub!\n", iface, uri, operation );
    *operation = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI client_GetAsync( IHttpClient *iface, IUriRuntimeClass *uri, IInspectable **operation )
{
    FIXME( "iface %p, uri %p, operation %p stub!\n", iface, uri, operation );
    *operation = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI client_GetWithOptionAsync( IHttpClient *iface, IUriRuntimeClass *uri, INT32 option, IInspectable **operation )
{
    FIXME( "iface %p, uri %p, option %d, operation %p stub!\n", iface, uri, option, operation );
    *operation = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI client_GetBufferAsync( IHttpClient *iface, IUriRuntimeClass *uri, IInspectable **operation )
{
    FIXME( "iface %p, uri %p, operation %p stub!\n", iface, uri, operation );
    *operation = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI client_GetInputStreamAsync( IHttpClient *iface, IUriRuntimeClass *uri, IInspectable **operation )
{
    FIXME( "iface %p, uri %p, operation %p stub!\n", iface, uri, operation );
    *operation = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI client_GetStringAsync( IHttpClient *iface, IUriRuntimeClass *uri, IInspectable **operation )
{
    FIXME( "iface %p, uri %p, operation %p stub!\n", iface, uri, operation );
    *operation = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI client_PostAsync( IHttpClient *iface, IUriRuntimeClass *uri, IInspectable *content, IInspectable **operation )
{
    FIXME( "iface %p, uri %p, content %p, operation %p stub!\n", iface, uri, content, operation );
    *operation = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI client_PutAsync( IHttpClient *iface, IUriRuntimeClass *uri, IInspectable *content, IInspectable **operation )
{
    FIXME( "iface %p, uri %p, content %p, operation %p stub!\n", iface, uri, content, operation );
    *operation = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI client_SendRequestAsync( IHttpClient *iface, IInspectable *request, IInspectable **operation )
{
    FIXME( "iface %p, request %p, operation %p stub!\n", iface, request, operation );
    *operation = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI client_SendRequestWithOptionAsync( IHttpClient *iface, IInspectable *request, INT32 option, IInspectable **operation )
{
    FIXME( "iface %p, request %p, option %d, operation %p stub!\n", iface, request, option, operation );
    *operation = NULL;
    return E_NOTIMPL;
}

static HRESULT WINAPI client_get_DefaultRequestHeaders( IHttpClient *iface, IInspectable **value )
{
    FIXME( "iface %p, value %p stub!\n", iface, value );
    *value = NULL;
    return E_NOTIMPL;
}

static const struct IHttpClientVtbl client_vtbl =
{
    client_QueryInterface,
    client_AddRef,
    client_Release,
    /* IInspectable methods */
    client_GetIids,
    client_GetRuntimeClassName,
    client_GetTrustLevel,
    /* IHttpClient methods */
    client_DeleteAsync,
    client_GetAsync,
    client_GetWithOptionAsync,
    client_GetBufferAsync,
    client_GetInputStreamAsync,
    client_GetStringAsync,
    client_PostAsync,
    client_PutAsync,
    client_SendRequestAsync,
    client_SendRequestWithOptionAsync,
    client_get_DefaultRequestHeaders,
};

DEFINE_IINSPECTABLE_( client_closable, IClosable, struct client, client_from_IClosable, IClosable_iface, &impl->IHttpClient_iface )

static HRESULT WINAPI client_closable_Close( IClosable *iface )
{
    TRACE( "iface %p.\n", iface );
    return S_OK;
}

static const struct IClosableVtbl client_closable_vtbl =
{
    client_closable_QueryInterface,
    client_closable_AddRef,
    client_closable_Release,
    /* IInspectable methods */
    client_closable_GetIids,
    client_closable_GetRuntimeClassName,
    client_closable_GetTrustLevel,
    /* IClosable methods */
    client_closable_Close,
};

static HRESULT create_client( IHttpFilter *filter, IHttpClient **out )
{
    struct client *impl;

    *out = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    impl->IHttpClient_iface.lpVtbl = &client_vtbl;
    impl->IClosable_iface.lpVtbl = &client_closable_vtbl;
    impl->ref = 1;
    if ((impl->filter = filter)) IHttpFilter_AddRef( filter );

    *out = &impl->IHttpClient_iface;
    return S_OK;
}

static inline struct factory *impl_from_IActivationFactory( IActivationFactory *iface )
{
    return CONTAINING_RECORD( iface, struct factory, IActivationFactory_iface );
}

static HRESULT WINAPI client_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct factory *impl = impl_from_IActivationFactory( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
        *out = &impl->IActivationFactory_iface;
    else if (IsEqualGUID( iid, &IID_IHttpClientFactory ))
        *out = &impl->IHttpClientFactory_iface;
    else
    {
        FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
        *out = NULL;
        return E_NOINTERFACE;
    }

    IInspectable_AddRef( (IInspectable *)*out );
    return S_OK;
}

static ULONG WINAPI client_factory_AddRef( IActivationFactory *iface )
{
    struct factory *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI client_factory_Release( IActivationFactory *iface )
{
    struct factory *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static HRESULT WINAPI client_factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    FIXME( "iface %p, iid_count %p, iids %p stub!\n", iface, iid_count, iids );
    return E_NOTIMPL;
}

static HRESULT WINAPI client_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    FIXME( "iface %p, class_name %p stub!\n", iface, class_name );
    return E_NOTIMPL;
}

static HRESULT WINAPI client_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    FIXME( "iface %p, trust_level %p stub!\n", iface, trust_level );
    return E_NOTIMPL;
}

static HRESULT WINAPI client_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    TRACE( "iface %p, instance %p.\n", iface, instance );
    return create_client( NULL, (IHttpClient **)instance );
}

static const struct IActivationFactoryVtbl client_factory_vtbl =
{
    client_factory_QueryInterface,
    client_factory_AddRef,
    client_factory_Release,
    /* IInspectable methods */
    client_factory_GetIids,
    client_factory_GetRuntimeClassName,
    client_factory_GetTrustLevel,
    /* IActivationFactory methods */
    client_factory_ActivateInstance,
};

DEFINE_IINSPECTABLE( client_statics, IHttpClientFactory, struct factory, IActivationFactory_iface )

static HRESULT WINAPI client_statics_Create( IHttpClientFactory *iface, IHttpFilter *filter, IHttpClient **client )
{
    TRACE( "iface %p, filter %p, client %p.\n", iface, filter, client );
    if (!filter) return E_POINTER;
    return create_client( filter, client );
}

static const struct IHttpClientFactoryVtbl client_statics_vtbl =
{
    client_statics_QueryInterface,
    client_statics_AddRef,
    client_statics_Release,
    /* IInspectable methods */
    client_statics_GetIids,
    client_statics_GetRuntimeClassName,
    client_statics_GetTrustLevel,
    /* IHttpClientFactory methods */
    client_statics_Create,
};

static HRESULT WINAPI filter_factory_QueryInterface( IActivationFactory *iface, REFIID iid, void **out )
{
    struct factory *impl = impl_from_IActivationFactory( iface );

    TRACE( "iface %p, iid %s, out %p.\n", iface, debugstr_guid( iid ), out );

    if (IsEqualGUID( iid, &IID_IUnknown ) ||
        IsEqualGUID( iid, &IID_IInspectable ) ||
        IsEqualGUID( iid, &IID_IAgileObject ) ||
        IsEqualGUID( iid, &IID_IActivationFactory ))
        *out = &impl->IActivationFactory_iface;
    else
    {
        FIXME( "%s not implemented, returning E_NOINTERFACE.\n", debugstr_guid( iid ) );
        *out = NULL;
        return E_NOINTERFACE;
    }

    IInspectable_AddRef( (IInspectable *)*out );
    return S_OK;
}

static ULONG WINAPI filter_factory_AddRef( IActivationFactory *iface )
{
    struct factory *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedIncrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static ULONG WINAPI filter_factory_Release( IActivationFactory *iface )
{
    struct factory *impl = impl_from_IActivationFactory( iface );
    ULONG ref = InterlockedDecrement( &impl->ref );
    TRACE( "iface %p, ref %lu.\n", iface, ref );
    return ref;
}

static HRESULT WINAPI filter_factory_GetIids( IActivationFactory *iface, ULONG *iid_count, IID **iids )
{
    FIXME( "iface %p, iid_count %p, iids %p stub!\n", iface, iid_count, iids );
    return E_NOTIMPL;
}

static HRESULT WINAPI filter_factory_GetRuntimeClassName( IActivationFactory *iface, HSTRING *class_name )
{
    FIXME( "iface %p, class_name %p stub!\n", iface, class_name );
    return E_NOTIMPL;
}

static HRESULT WINAPI filter_factory_GetTrustLevel( IActivationFactory *iface, TrustLevel *trust_level )
{
    FIXME( "iface %p, trust_level %p stub!\n", iface, trust_level );
    return E_NOTIMPL;
}

static HRESULT WINAPI filter_factory_ActivateInstance( IActivationFactory *iface, IInspectable **instance )
{
    struct filter *impl;

    TRACE( "iface %p, instance %p.\n", iface, instance );

    *instance = NULL;
    if (!(impl = calloc( 1, sizeof(*impl) ))) return E_OUTOFMEMORY;

    impl->IHttpBaseProtocolFilter_iface.lpVtbl = &filter_vtbl;
    impl->IHttpFilter_iface.lpVtbl = &http_filter_vtbl;
    impl->IClosable_iface.lpVtbl = &filter_closable_vtbl;
    impl->ref = 1;
    impl->allow_auto_redirect = TRUE;
    impl->allow_ui = TRUE;
    impl->automatic_decompression = TRUE;
    impl->use_proxy = TRUE;
    impl->max_connections = 6;

    *instance = (IInspectable *)&impl->IHttpBaseProtocolFilter_iface;
    return S_OK;
}

static const struct IActivationFactoryVtbl filter_factory_vtbl =
{
    filter_factory_QueryInterface,
    filter_factory_AddRef,
    filter_factory_Release,
    /* IInspectable methods */
    filter_factory_GetIids,
    filter_factory_GetRuntimeClassName,
    filter_factory_GetTrustLevel,
    /* IActivationFactory methods */
    filter_factory_ActivateInstance,
};

static struct factory client_factory = {{&client_factory_vtbl}, {&client_statics_vtbl}, 1};
static struct factory filter_factory = {{&filter_factory_vtbl}, .ref = 1};

IActivationFactory *http_client_factory = &client_factory.IActivationFactory_iface;
IActivationFactory *http_filter_factory = &filter_factory.IActivationFactory_iface;
